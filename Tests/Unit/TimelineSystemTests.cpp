#include <doctest/doctest.h>
#include <memory>
#include <string>
#include "Core/Assets/TimelineAsset.h"
#include "Core/ComponentRegistry.h"
#include "Core/Components/MaterialComponent.h"
#include "Core/Components/NameComponent.h"
#include "Core/Components/TimelineComponent.h"
#include "Core/Components/TransformComponent.h"
#include "Core/Systems/TimelineSystem.h"
#include "Core/Timeline.h"
#include "Fakes/FakeServices.h"

using namespace Elysium;

namespace {

// A world with every component registered, a TimelineSystem over it, and fake assets the
// test puts its timelines in.
struct TimelineFixture {
    Tests::FakeServices services;
    World world;
    Systems::TimelineSystem system;
    Entity root;

    TimelineFixture() : system(Context{&services.locator, nullptr, &world}) {
        ComponentRegistry::Instance().RegisterAllComponents(world);
        root = Named("Card");
        world.AddComponent(root, TransformComponent());
    }

    Entity Named(const std::string& name) {
        Entity e = world.CreateEntity();
        world.AddComponent(e, NameComponent(name));
        return e;
    }

    void Put(const std::string& path, const std::string& xml) {
        auto asset = std::make_unique<TimelineAsset>(Path(path));
        std::string error;
        REQUIRE_MESSAGE(asset->GetData().Parse(xml, error), error);
        services.assets.Put(std::move(asset));
    }

    int Play(const std::string& path, TimelineValues parameters = {}) {
        if (!world.HasComponent<TimelineComponent>(root)) world.AddComponent(root, TimelineComponent());
        return Timelines().Play(path, std::move(parameters));
    }

    TimelineComponent& Timelines() { return world.GetComponent<TimelineComponent>(root); }
    float X(Entity e) { return world.GetComponent<TransformComponent>(e).localX; }
};

const char* kSlide = R"(
    <Timeline>
        <Track component="Transform" field="x">
            <Key time="0" value="0" />
            <Key time="1" value="10" />
        </Track>
        <Event time="0.5" name="Half" />
    </Timeline>)";

}  // namespace

TEST_CASE("A timeline writes its fields from its first frame and is done at its end") {
    TimelineFixture f;
    f.Put("Timelines/Slide.xml", kSlide);
    f.world.GetComponent<TransformComponent>(f.root).localX = 99.0f;
    int id = f.Play("Timelines/Slide.xml");

    f.system.Update(0.016f);  // starts at its start
    CHECK(f.X(f.root) == 0.0f);
    CHECK_FALSE(f.Timelines().Done(id));

    f.system.Update(0.5f);
    CHECK(f.X(f.root) == doctest::Approx(5.0f));

    f.system.Update(0.5f);
    CHECK(f.X(f.root) == 10.0f);
    CHECK(f.Timelines().Done(id));
}

TEST_CASE("Events are marked fired once play passes them; a finished timeline has fired them all") {
    TimelineFixture f;
    f.Put("Timelines/Slide.xml", kSlide);
    int id = f.Play("Timelines/Slide.xml");

    f.system.Update(0.0f);
    f.system.Update(0.4f);
    CHECK_FALSE(f.Timelines().Fired(id, "Half"));
    f.system.Update(0.2f);
    CHECK(f.Timelines().Fired(id, "Half"));
    f.system.Update(1.0f);
    CHECK(f.Timelines().Done(id));
    CHECK(f.Timelines().Fired(id, "Half"));
}

TEST_CASE("A track targets children by name, through prefab instance prefixes") {
    TimelineFixture f;
    Entity face = f.Named("Spawn3::Face");
    Entity frame = f.Named("Spawn3::Frame");
    f.world.AddComponent(frame, TransformComponent());
    f.world.AddChild(f.root, face);
    f.world.AddChild(face, frame);
    f.Put("Timelines/Child.xml", R"(
        <Timeline>
            <Track target="Face/Frame" component="Transform" field="x"><Key time="0" value="7" /></Track>
        </Timeline>)");
    f.Play("Timelines/Child.xml");
    f.system.Update(0.0f);
    CHECK(f.X(frame) == 7.0f);
}

TEST_CASE("Parameters fill in keys; a timeline that can't start is dropped") {
    TimelineFixture f;
    f.Put("Timelines/From.xml", R"(
        <Timeline>
            <Parameter name="StartX" type="float" />
            <Track component="Transform" field="x">
                <Key time="0" value="$StartX" />
                <Key time="1" value="0" />
            </Track>
        </Timeline>)");

    int given = f.Play("Timelines/From.xml", {{"StartX", Value(40.0f)}});
    f.system.Update(0.0f);
    CHECK(f.X(f.root) == 40.0f);
    f.Timelines().Stop(given);

    int missing = f.Play("Timelines/From.xml");
    f.system.Update(0.0f);
    CHECK(f.Timelines().Done(missing));
}

TEST_CASE("Tracks naming a missing child or field stop the timeline from starting") {
    TimelineFixture f;
    f.Put("Timelines/BadTarget.xml", R"(
        <Timeline><Track target="Nope" component="Transform" field="x"><Key time="0" value="1" /></Track></Timeline>)");
    f.Put("Timelines/BadField.xml", R"(
        <Timeline><Track component="Transform" field="nope"><Key time="0" value="1" /></Track></Timeline>)");
    int target = f.Play("Timelines/BadTarget.xml");
    f.system.Update(0.0f);
    CHECK(f.Timelines().Done(target));
    int field = f.Play("Timelines/BadField.xml");
    f.system.Update(0.0f);
    CHECK(f.Timelines().Done(field));
}

TEST_CASE("Queued timelines play one after another") {
    TimelineFixture f;
    f.Put("Timelines/Slide.xml", kSlide);
    f.Put("Timelines/Jump.xml", R"(
        <Timeline><Track component="Transform" field="x"><Key time="0" value="50" /><Key time="1" value="60" /></Track></Timeline>)");
    int first = f.Play("Timelines/Slide.xml");
    int second = f.Play("Timelines/Jump.xml");

    f.system.Update(0.0f);
    f.system.Update(0.5f);
    CHECK(f.X(f.root) == doctest::Approx(5.0f));
    CHECK_FALSE(f.Timelines().Done(second));

    f.system.Update(0.5f);  // the first ends; the second starts on the same frame
    CHECK(f.Timelines().Done(first));
    CHECK(f.X(f.root) == 50.0f);
}

TEST_CASE("Stopping a timeline leaves its fields where they are") {
    TimelineFixture f;
    f.Put("Timelines/Slide.xml", kSlide);
    int id = f.Play("Timelines/Slide.xml");
    f.system.Update(0.0f);
    f.system.Update(0.5f);
    f.Timelines().Stop(id);
    f.system.Update(0.5f);
    CHECK(f.Timelines().Done(id));
    CHECK(f.X(f.root) == doctest::Approx(5.0f));
}

TEST_CASE("A looping timeline plays until it's stopped") {
    TimelineFixture f;
    f.Put("Timelines/Loop.xml", R"(
        <Timeline wrap="Loop"><Track component="Transform" field="x"><Key time="0" value="0" /><Key time="1" value="10" /></Track></Timeline>)");
    int id = f.Play("Timelines/Loop.xml");
    f.system.Update(0.0f);
    f.system.Update(1.25f);
    CHECK(f.X(f.root) == doctest::Approx(2.5f));
    CHECK_FALSE(f.Timelines().Done(id));
}

TEST_CASE("A timeline waits for its asset while it loads, and is dropped if it never does") {
    TimelineFixture f;
    f.services.assets.loading = true;
    int id = f.Play("Timelines/Missing.xml");
    f.system.Update(0.0f);
    CHECK_FALSE(f.Timelines().Done(id));
    CHECK(f.services.assets.requested == std::vector<std::string>{"Timelines/Missing.xml"});

    f.services.assets.loading = false;
    f.system.Update(0.0f);
    CHECK(f.Timelines().Done(id));
}

TEST_CASE("A track can drive a material layer's uniform") {
    TimelineFixture f;
    MaterialComponent material;
    material.layers.push_back(MaterialLayer{"Fire"});
    material.layers.push_back(MaterialLayer{"Texture"});
    f.world.AddComponent(f.root, material);
    f.Put("Timelines/Burn.xml", R"(
        <Timeline>
            <Track component="Material" field="Texture.uDissolve">
                <Key time="0" value="0" />
                <Key time="1" value="1" />
            </Track>
            <Track component="Material" field="Texture.uEdge"><Key time="0" value="0.25 0.75 1" /></Track>
        </Timeline>)");
    f.Play("Timelines/Burn.xml");
    f.system.Update(0.0f);
    f.system.Update(0.5f);
    auto& layer = f.world.GetComponent<MaterialComponent>(f.root).layers[1];
    CHECK(layer.overrides.at("uDissolve").As<float>() == doctest::Approx(0.5f));
    CHECK(layer.overrides.at("uEdge") == Value(Vector3{0.25f, 0.75f, 1.0f}));
    CHECK(f.world.GetComponent<MaterialComponent>(f.root).layers[0].overrides.empty());
}

TEST_CASE("A bound timeline can be applied at any time, backwards too, for scrubbing") {
    TimelineFixture f;
    Timeline timeline;
    std::string error;
    REQUIRE(timeline.Parse(kSlide, error));
    std::vector<TimelineChannel> channels;
    REQUIRE_MESSAGE(BindTimeline(f.world, f.root, timeline, {}, channels, error), error);
    ApplyChannels(f.world, f.root, channels, 0.75f);
    CHECK(f.X(f.root) == doctest::Approx(7.5f));
    ApplyChannels(f.world, f.root, channels, 0.25f);
    CHECK(f.X(f.root) == doctest::Approx(2.5f));
}

TEST_CASE("A cloned entity's timeline plays on the clone, not the entity it was cloned from") {
    TimelineFixture f;
    f.Put("Timelines/Slide.xml", kSlide);
    f.Play("Timelines/Slide.xml");
    f.system.Update(0.0f);
    f.system.Update(0.5f);

    Entity clone = f.world.CloneEntity(f.root);
    f.world.GetComponent<TransformComponent>(clone).localX = 99.0f;
    f.world.GetComponent<TransformComponent>(f.root).localX = -1.0f;
    f.system.Update(0.25f);
    CHECK(f.X(clone) == doctest::Approx(7.5f));
    CHECK(f.X(f.root) == doctest::Approx(7.5f));
}

TEST_CASE("Tracks find their target by name every frame, so a replaced child is the one played") {
    TimelineFixture f;
    Entity frame = f.Named("Frame");
    f.world.AddComponent(frame, TransformComponent());
    f.world.AddChild(f.root, frame);
    f.Put("Timelines/Child.xml", R"(
        <Timeline>
            <Track target="Frame" component="Transform" field="x"><Key time="0" value="0" /><Key time="1" value="10" /></Track>
        </Timeline>)");
    f.Play("Timelines/Child.xml");
    f.system.Update(0.0f);

    f.world.DestroyEntity(frame);
    Entity replacement = f.Named("Frame");
    f.world.AddComponent(replacement, TransformComponent());
    f.world.AddChild(f.root, replacement);
    f.system.Update(0.5f);
    CHECK(f.X(replacement) == doctest::Approx(5.0f));
}

namespace {

const TimelineField* FindField(const std::vector<TimelineField>& fields, const std::string& target,
                               const std::string& component, const std::string& field) {
    for (const auto& f : fields) {
        if (f.target == target && f.component == component && f.field == field) return &f;
    }
    return nullptr;
}

}  // namespace

TEST_CASE("SampleFields reads every keyable field under a root, as tracks would address it") {
    TimelineFixture f;
    f.world.GetComponent<TransformComponent>(f.root).localX = 3.0f;
    Entity frame = f.Named("Spawn1::Frame");
    f.world.AddComponent(frame, TransformComponent());
    MaterialComponent material;
    material.layers.push_back(MaterialLayer{"Texture"});
    material.layers[0].overrides["uDissolve"] = Value(0.5f);
    f.world.AddComponent(frame, material);
    f.world.AddChild(f.root, frame);

    auto fields = SampleFields(f.world, f.root);
    const TimelineField* x = FindField(fields, ".", "Transform", "x");
    REQUIRE(x);
    CHECK(x->value == Value(3.0f));
    CHECK(FindField(fields, "Frame", "Transform", "scaleY"));
    const TimelineField* dissolve = FindField(fields, "Frame", "Material", "Texture.uDissolve");
    REQUIRE(dissolve);
    CHECK(dissolve->value == Value(0.5f));
    CHECK_FALSE(FindField(fields, ".", "Name", "name"));  // text can't be played
}

TEST_CASE("ChangedFields finds what was edited between two samples") {
    TimelineFixture f;
    auto before = SampleFields(f.world, f.root);
    f.world.GetComponent<TransformComponent>(f.root).localY = 8.0f;
    auto changed = ChangedFields(before, SampleFields(f.world, f.root));
    REQUIRE(changed.size() == 1);
    CHECK(changed[0].field == "y");
    CHECK(changed[0].value == Value(8.0f));
}

TEST_CASE("A track's value type comes from its field, or for a uniform from how it's keyed") {
    TimelineFixture f;
    CHECK(TrackValueType(TimelineTrack{".", "Transform", "x", {}}, {}) == "float");
    CHECK(TrackValueType(TimelineTrack{".", "Model", "emissive", {}}, {}) == "vec4");
    CHECK(TrackValueType(TimelineTrack{".", "Name", "name", {}}, {}).empty());
    TimelineTrack uniform{"Frame", "Material", "Texture.uEdge", {{0.0f, "0.25 0.75 1", Ease::Linear}}};
    CHECK(TrackValueType(uniform, {}) == "vec3");
}
