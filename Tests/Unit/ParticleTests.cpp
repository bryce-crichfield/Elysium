#include <doctest/doctest.h>
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include "Core/AssetKind.h"
#include "Core/Assets/ParticleEffectAsset.h"
#include "Core/ComponentRegistry.h"
#include "Core/Components/ParticleComponent.h"
#include "Core/Components/TransformComponent.h"
#include "Core/Particles.h"
#include "Core/Systems/ParticleSystem.h"
#include "Fakes/FakeServices.h"

using namespace Elysium;

namespace {

ParticleEffect Parsed(const std::string& xml) {
    ParticleEffect effect;
    std::string error;
    REQUIRE_MESSAGE(effect.Parse(xml, error), error);
    return effect;
}

std::string ParseError(const std::string& xml) {
    ParticleEffect effect;
    std::string error;
    CHECK_FALSE(effect.Parse(xml, error));
    return error;
}

// Ten a second, each living one second, rising straight up at 10.
const char* kSteady = R"(
    <ParticleEffect>
        <Emitter texture="Textures/Dot.png" rate="10" lifetime="1" speed="10"/>
    </ParticleEffect>)";

const char* kBurst = R"(
    <ParticleEffect duration="0.5">
        <Emitter texture="Textures/Dot.png" burst="8" lifetime="1" speed="10"/>
    </ParticleEffect>)";

float Length(Vector3 v) {
    return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
}

struct ParticleFixture {
    Tests::FakeServices services;
    World world;
    Systems::ParticleSystem system;
    Entity entity;

    ParticleFixture() : system(Context{&services.locator, nullptr, &world}) {
        ComponentRegistry::Instance().RegisterAllComponents(world);
        entity = world.CreateEntity();
        world.AddComponent(entity, TransformComponent());
        world.AddComponent(entity, ParticleComponent());
        Particles().effect = "Particles/Test.xml";
    }

    void Put(const std::string& path, const std::string& xml) {
        auto asset = std::make_unique<ParticleEffectAsset>(Path(path));
        asset->GetData() = Parsed(xml);
        services.assets.Put(std::move(asset));
    }

    ParticleComponent& Particles() { return world.GetComponent<ParticleComponent>(entity); }
    size_t Count() { return Particles().state.Count(); }
};

}  // namespace

TEST_CASE("A particle effect reads its emitters") {
    const ParticleEffect effect = Parsed(R"(
        <ParticleEffect duration="2">
            <Emitter name="Embers" texture="Textures/Dot.png" blend="Additive" rate="5" burst="3" radius="4"
                     lifetime="0.5 1.5" speed="10 20" spread="30" gravity="-9" drag="0.5"
                     startSize="6" endSize="2" startColor="#FF0000FF" endColor="#0000FF00" fadeIn="0.25"/>
            <Emitter texture="Textures/Smoke.png" lifetime="2"/>
        </ParticleEffect>)");

    CHECK(effect.duration == 2.0f);
    REQUIRE(effect.emitters.size() == 2);
    const ParticleEmitter& embers = effect.emitters[0];
    CHECK(embers.name == "Embers");
    CHECK(embers.texture == "Textures/Dot.png");
    CHECK(embers.blend == BlendMode::Additive);
    CHECK(embers.rate == 5.0f);
    CHECK(embers.burst == 3);
    CHECK(embers.radius == 4.0f);
    CHECK(embers.lifetime.min == 0.5f);
    CHECK(embers.lifetime.max == 1.5f);
    CHECK(embers.speed.min == 10.0f);
    CHECK(embers.speed.max == 20.0f);
    CHECK(embers.spread == 30.0f);
    CHECK(embers.gravity == -9.0f);
    CHECK(embers.drag == 0.5f);
    CHECK(embers.fadeIn == 0.25f);

    CHECK(effect.emitters[1].blend == BlendMode::Alpha);
    CHECK(effect.emitters[1].lifetime.min == 2.0f);  // one number is both ends
    CHECK(effect.emitters[1].lifetime.max == 2.0f);
}

TEST_CASE("A broken particle effect says what's wrong") {
    CHECK(ParseError("<Prefab/>").find("ParticleEffect") != std::string::npos);
    CHECK(ParseError(R"(<ParticleEffect><Emitter texture="a.png" blend="Glowy"/></ParticleEffect>)").find("Glowy") != std::string::npos);
    CHECK(ParseError(R"(<ParticleEffect><Emitter texture="a.png" speed="fast"/></ParticleEffect>)").find("speed") != std::string::npos);
    CHECK(ParseError(R"(<ParticleEffect><Emitter texture="a.png" lifetime="0"/></ParticleEffect>)").find("lifetime") != std::string::npos);
}

TEST_CASE("A particle effect saves everything it loads") {
    ParticleEffect effect;
    effect.duration = 2.5f;
    ParticleEmitter& emitter = effect.emitters.emplace_back();
    emitter.name = "Sparks & \"smoke\"";
    emitter.texture = "Textures/Dot.png";
    emitter.blend = BlendMode::Additive;
    emitter.rate = 12.5f;
    emitter.burst = 7;
    emitter.radius = 3.0f;
    emitter.lifetime = {0.6f, 1.7f};
    emitter.speed = {5.0f, 5.0f};
    emitter.spread = 45.0f;
    emitter.gravity = -8.0f;
    emitter.drag = 0.3f;
    emitter.startSize = 4.0f;
    emitter.endSize = 0.0f;
    emitter.startColor = {1, 2, 3, 4};
    emitter.endColor = {5, 6, 7, 8};
    emitter.fadeIn = 0.2f;
    effect.emitters.emplace_back();  // all defaults

    CHECK(Parsed(effect.ToXml()) == effect);
    CHECK(effect.ToXml().find("\"0.6 1.7\"") != std::string::npos);  // as short as it was typed
    CHECK(Parsed("<ParticleEffect/>") == ParticleEffect{});
}

TEST_CASE("An emitter with no texture draws the engine's soft dot") {
    ParticleEmitter emitter;
    CHECK(emitter.TexturePath().GetRoot() == PathRoot::Engine);
    emitter.texture = "Textures/Dot.png";
    CHECK(emitter.TexturePath() == Path("Textures/Dot.png"));
}

TEST_CASE("A particle's size and color run from start to end over its life") {
    const ParticleEffect effect = Parsed(R"(
        <ParticleEffect>
            <Emitter texture="a.png" startSize="10" endSize="20" startColor="#FF0000FF" endColor="#0000FFFF" fadeIn="0.5"/>
        </ParticleEffect>)");
    const ParticleEmitter& emitter = effect.emitters[0];

    CHECK(emitter.SizeAt(0.0f) == 10.0f);
    CHECK(emitter.SizeAt(0.5f) == 15.0f);
    CHECK(emitter.SizeAt(1.0f) == 20.0f);
    CHECK(emitter.ColorAt(0.0f).a == 0);
    CHECK(emitter.ColorAt(0.25f).a == doctest::Approx(127).epsilon(0.02));
    CHECK(emitter.ColorAt(0.5f).a == 255);
    CHECK(emitter.ColorAt(1.0f).r == 0);
    CHECK(emitter.ColorAt(1.0f).b == 255);
}

TEST_CASE("An emitter spawns at its rate and its particles expire") {
    const ParticleEffect effect = Parsed(kSteady);
    ParticleState state;

    for (int i = 0; i < 32; ++i)
        state.Update(effect, {}, true, 1.0f / 64.0f);
    CHECK(state.Count() == 5);

    for (int i = 0; i < 640; ++i)
        state.Update(effect, {}, true, 1.0f / 64.0f);
    CHECK(state.Count() >= 9);  // as many born as die
    CHECK(state.Count() <= 11);
}

TEST_CASE("How many particles are alive doesn't depend on the frame rate") {
    const ParticleEffect effect = Parsed(kSteady);
    ParticleState fine, coarse;
    for (int i = 0; i < 256; ++i)
        fine.Update(effect, {}, true, 1.0f / 64.0f);
    coarse.Update(effect, {}, true, 4.0f);

    CHECK(std::abs((int)fine.Count() - (int)coarse.Count()) <= 1);
    // Spawned across the long frame, not all at its end.
    const auto& particles = coarse.emitters[0].particles;
    const auto [low, high] = std::minmax_element(particles.begin(), particles.end(), [](auto& a, auto& b) { return a.position.y < b.position.y; });
    CHECK(high->position.y - low->position.y > 5.0f);
}

TEST_CASE("Switched off, an effect spawns nothing more and its particles live out their lives") {
    const ParticleEffect effect = Parsed(kSteady);
    ParticleState state;
    state.Update(effect, {}, true, 0.5f);
    const size_t alive = state.Count();
    REQUIRE(alive > 0);

    state.Update(effect, {}, false, 0.1f);
    CHECK(state.Count() == alive);
    state.Update(effect, {}, false, 1.0f);
    CHECK(state.Count() == 0);
}

TEST_CASE("A burst comes once each time the effect starts") {
    const ParticleEffect effect = Parsed(kBurst);
    ParticleState state;
    state.Update(effect, {}, true, 0.01f);
    CHECK(state.Count() == 8);
    state.Update(effect, {}, true, 0.01f);
    CHECK(state.Count() == 8);

    state.Update(effect, {}, false, 0.01f);
    state.Update(effect, {}, true, 0.01f);
    CHECK(state.Count() == 16);
}

TEST_CASE("An effect with a duration stops spawning when it's over") {
    const ParticleEffect effect = Parsed(R"(
        <ParticleEffect duration="0.5">
            <Emitter texture="a.png" rate="100" lifetime="10"/>
        </ParticleEffect>)");
    ParticleState state;
    state.Update(effect, {}, true, 0.25f);
    CHECK(state.Count() == 25);
    state.Update(effect, {}, true, 3.0f);
    CHECK(state.Count() == 50);
}

TEST_CASE("Particles start within the radius and leave within the spread") {
    const ParticleEffect effect = Parsed(R"(
        <ParticleEffect>
            <Emitter texture="a.png" burst="200" radius="5" lifetime="1" speed="10 20" spread="30"/>
        </ParticleEffect>)");
    ParticleState state;
    const Vector3 origin{100, 50, -20};
    state.Update(effect, origin, true, 0.0f);

    REQUIRE(state.Count() == 200);
    for (const Particle& p : state.emitters[0].particles) {
        CHECK(Length({p.position.x - origin.x, p.position.y - origin.y, p.position.z - origin.z}) <= 5.001f);
        const float speed = Length(p.velocity);
        CHECK(speed >= 9.99f);
        CHECK(speed <= 20.01f);
        CHECK(p.velocity.y / speed >= std::cos(30.0f * DegToRad) - 0.001f);
    }
}

TEST_CASE("Gravity pulls particles down and drag slows them") {
    const char* xml = R"(<ParticleEffect><Emitter texture="a.png" burst="1" lifetime="9" speed="10" gravity="4"/>
                         <Emitter texture="a.png" burst="1" lifetime="9" speed="10" drag="1"/></ParticleEffect>)";
    const ParticleEffect effect = Parsed(xml);
    ParticleState state;
    for (int i = 0; i <= 100; ++i)
        state.Update(effect, {}, true, i == 0 ? 0.0f : 0.01f);

    CHECK(state.emitters[0].particles[0].velocity.y == doctest::Approx(6.0f).epsilon(0.01));
    CHECK(state.emitters[1].particles[0].velocity.y == doctest::Approx(10.0f * std::exp(-1.0f)).epsilon(0.01));
}

TEST_CASE("Live particles stay in the world when their emitter moves") {
    const ParticleEffect effect = Parsed(kBurst);
    ParticleState state;
    state.Update(effect, {}, true, 0.0f);
    state.Update(effect, {500, 0, 0}, true, 0.1f);
    CHECK(state.emitters[0].particles[0].position.x == doctest::Approx(0.0f));
}

TEST_CASE("The particle system plays an entity's effect where it stands") {
    ParticleFixture f;
    f.Put("Particles/Test.xml", kBurst);
    auto& transform = f.world.GetComponent<TransformComponent>(f.entity);
    transform.worldX = 10.0f;
    transform.worldY = 20.0f;
    transform.worldZ = 30.0f;

    f.system.Update(0.0f);
    REQUIRE(f.Count() == 8);
    const Particle& p = f.Particles().state.emitters[0].particles[0];
    CHECK(p.position.x == doctest::Approx(10.0f));  // in GL: height is y, ground depth doubled
    CHECK(p.position.y == doctest::Approx(30.0f));
    CHECK(p.position.z == doctest::Approx(40.0f));
}

TEST_CASE("The particle system requests what isn't loaded and waits for it") {
    ParticleFixture f;
    f.system.Update(0.1f);
    f.system.Update(0.1f);
    CHECK(f.Count() == 0);
    CHECK(f.services.assets.requested == std::vector<std::string>{"Particles/Test.xml"});

    f.Put("Particles/Test.xml", kBurst);
    f.system.Update(0.0f);
    f.system.Update(0.0f);
    CHECK(f.Count() == 8);  // the burst wasn't lost to the wait
    CHECK(f.services.assets.requested == std::vector<std::string>{"Particles/Test.xml", "Textures/Dot.png"});
}

TEST_CASE("Changing an entity's effect drops the old one's particles") {
    ParticleFixture f;
    f.Put("Particles/Test.xml", kBurst);
    f.Put("Particles/Other.xml", R"(<ParticleEffect><Emitter texture="Textures/Dot.png" burst="3"/></ParticleEffect>)");
    f.system.Update(0.0f);
    REQUIRE(f.Count() == 8);

    f.Particles().effect = "Particles/Other.xml";
    f.system.Update(0.0f);
    CHECK(f.Count() == 3);
}

TEST_CASE("Two entities playing one effect don't move in step") {
    ParticleFixture f;
    f.Put("Particles/Test.xml", R"(<ParticleEffect><Emitter texture="a.png" burst="1" radius="50"/></ParticleEffect>)");
    const Entity other = f.world.CreateEntity();
    f.world.AddComponent(other, TransformComponent());
    ParticleComponent particles;
    particles.effect = "Particles/Test.xml";
    f.world.AddComponent(other, particles);

    f.system.Update(0.0f);
    const float a = f.Particles().state.emitters[0].particles[0].position.x;
    const float b = f.world.GetComponent<ParticleComponent>(other).state.emitters[0].particles[0].position.x;
    CHECK(a != b);
}

TEST_CASE("Particle effects live in the Particles folder") {
    CHECK(AssetKindOf("Particles/Fire.xml") == AssetKind::ParticleEffect);
    CHECK(AssetKindOf("Particles/Fire.png") == std::nullopt);
}
