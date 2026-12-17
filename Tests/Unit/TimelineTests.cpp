#include <doctest/doctest.h>
#include <string>
#include <vector>
#include "Core/Timeline.h"

using namespace Elysium;

namespace {

Timeline Parsed(const std::string& xml) {
    Timeline timeline;
    std::string error;
    REQUIRE_MESSAGE(timeline.Parse(xml, error), error);
    return timeline;
}

std::string ParseError(const std::string& xml) {
    Timeline timeline;
    std::string error;
    CHECK_FALSE(timeline.Parse(xml, error));
    return error;
}

std::vector<std::string> Events(const Timeline& timeline, float from, float to) {
    std::vector<std::string> names;
    timeline.ForEachEvent(from, to, [&](const TimelineEvent& e) { names.push_back(e.name); });
    return names;
}

std::vector<SampledKey> FloatKeys(std::initializer_list<std::pair<float, float>> keys, Ease ease = Ease::Linear) {
    std::vector<SampledKey> out;
    for (auto [time, value] : keys)
        out.push_back({time, Value(value), ease});
    return out;
}

}  // namespace

TEST_CASE("Timeline parses its parameters, tracks, keys and events") {
    Timeline t = Parsed(R"(
        <Timeline duration="2" wrap="Loop">
            <Parameter name="StartX" type="float" />
            <Parameter name="Size" type="vec2" default="1 2" />
            <Track target="Card/Frame" component="Transform" field="x">
                <Key time="0" value="$StartX" ease="Smooth" />
                <Key time="0.5" value="10" />
            </Track>
            <Event time="1.5" name="Released" />
        </Timeline>)");

    CHECK(t.duration == 2.0f);
    CHECK(t.wrap == TimelineWrap::Loop);
    REQUIRE(t.parameters.size() == 2);
    CHECK(t.parameters[0].name == "StartX");
    CHECK(t.parameters[0].type == "float");
    CHECK_FALSE(t.parameters[0].fallback);
    CHECK(t.parameters[1].fallback == "1 2");
    REQUIRE(t.tracks.size() == 1);
    CHECK(t.tracks[0].target == "Card/Frame");
    CHECK(t.tracks[0].component == "Transform");
    CHECK(t.tracks[0].field == "x");
    REQUIRE(t.tracks[0].keys.size() == 2);
    CHECK(t.tracks[0].keys[0].value == "$StartX");
    CHECK(t.tracks[0].keys[0].ease == Ease::Smooth);
    CHECK(t.tracks[0].keys[1].ease == Ease::Linear);
    REQUIRE(t.events.size() == 1);
    CHECK(t.events[0].name == "Released");
    CHECK(t.events[0].time == 1.5f);
}

TEST_CASE("Timeline defaults: plays once, targets its root, and lasts until its last key or event") {
    Timeline t = Parsed(R"(
        <Timeline>
            <Track component="Transform" field="x">
                <Key time="0.25" value="1" />
                <Key time="0.75" value="2" />
            </Track>
            <Event time="1.25" name="End" />
        </Timeline>)");
    CHECK(t.wrap == TimelineWrap::Once);
    CHECK(t.tracks[0].target == ".");
    CHECK(t.duration == 1.25f);
}

TEST_CASE("Timeline content ends at its last key or event, whatever its duration") {
    Timeline t = Parsed(R"(
        <Timeline duration="3">
            <Track component="Transform" field="x">
                <Key time="0.5" value="1" />
                <Key time="2" value="2" />
            </Track>
            <Event time="1.5" name="Mid" />
        </Timeline>)");
    CHECK(t.ContentEnd() == 2.0f);
    CHECK(t.duration == 3.0f);
    CHECK(Timeline{}.ContentEnd() == 0.0f);
}

TEST_CASE("Timeline sorts a track's keys by time") {
    Timeline t = Parsed(R"(
        <Timeline>
            <Track component="Transform" field="x">
                <Key time="1" value="b" />
                <Key time="0" value="a" />
            </Track>
        </Timeline>)");
    CHECK(t.tracks[0].keys[0].value == "a");
    CHECK(t.tracks[0].keys[1].value == "b");
}

TEST_CASE("Timeline rejects malformed files with a reason") {
    CHECK(ParseError("<Prefab />").find("Timeline") != std::string::npos);
    CHECK(ParseError(R"(<Timeline wrap="Bounce" />)").find("Bounce") != std::string::npos);
    CHECK(ParseError(R"(<Timeline><Track field="x"><Key time="0" value="1" /></Track></Timeline>)")
              .find("component") != std::string::npos);
    CHECK(ParseError(R"(<Timeline><Track component="Transform" field="x"><Key time="0" value="1" ease="Wobble" /></Track></Timeline>)")
              .find("Wobble") != std::string::npos);
    CHECK(ParseError(R"(<Timeline><Track component="Transform" field="x"><Key time="0" value="$Nope" /></Track></Timeline>)")
              .find("Nope") != std::string::npos);
    CHECK(ParseError(R"(<Timeline><Parameter name="A" type="string" /></Timeline>)").find("string") != std::string::npos);
    CHECK(ParseError(R"(<Timeline><Event time="-1" name="E" /></Timeline>)").find("time") != std::string::npos);
}

TEST_CASE("Timeline resolves parameters from what's given, then defaults") {
    Timeline t = Parsed(R"(
        <Timeline>
            <Parameter name="X" type="float" />
            <Parameter name="Size" type="vec2" default="1 2" />
            <Parameter name="Count" type="int" />
        </Timeline>)");
    TimelineValues out;
    std::string error;

    REQUIRE(t.ResolveParameters({{"X", Value(3.0f)}, {"Count", Value(2.0f)}}, out, error));
    CHECK(out.at("X") == Value(3.0f));
    CHECK(out.at("Size") == Value(Vector2{1, 2}));
    CHECK(out.at("Count") == Value(2));  // scripts only have numbers

    CHECK_FALSE(t.ResolveParameters({{"Count", Value(1)}}, out, error));
    CHECK(error.find("X") != std::string::npos);

    CHECK_FALSE(t.ResolveParameters({{"X", Value(Vector2{1, 1})}, {"Count", Value(1)}}, out, error));
    CHECK(error.find("X") != std::string::npos);

    CHECK_FALSE(t.ResolveParameters({{"X", Value(1.0f)}, {"Count", Value(1)}, {"Typo", Value(1.0f)}}, out, error));
    CHECK(error.find("Typo") != std::string::npos);
}

TEST_CASE("A key's value is parsed for the field's type, or substituted from a parameter") {
    TimelineValues params{{"Start", Value(Vector2{5, 6})}};
    std::string error;
    CHECK(ResolveKeyValue("0.5", "float", params, error) == Value(0.5f));
    CHECK(ResolveKeyValue("1, 2", "vec2", params, error) == Value(Vector2{1, 2}));
    CHECK(ResolveKeyValue("$Start", "vec2", params, error) == Value(Vector2{5, 6}));
    CHECK_FALSE(ResolveKeyValue("$Start", "float", params, error));
    CHECK(error.find("Start") != std::string::npos);
}

TEST_CASE("Sampling holds the end keys outside them and interpolates between") {
    auto keys = FloatKeys({{1.0f, 10.0f}, {2.0f, 20.0f}});
    CHECK(SampleKeys(keys, 0.0f).As<float>() == 10.0f);
    CHECK(SampleKeys(keys, 1.0f).As<float>() == 10.0f);
    CHECK(SampleKeys(keys, 1.5f).As<float>() == doctest::Approx(15.0f));
    CHECK(SampleKeys(keys, 2.0f).As<float>() == 20.0f);
    CHECK(SampleKeys(keys, 9.0f).As<float>() == 20.0f);
}

TEST_CASE("A key's ease shapes the stretch that leaves it") {
    CHECK(SampleKeys(FloatKeys({{0, 0}, {1, 10}}, Ease::Step), 0.99f).As<float>() == 0.0f);
    CHECK(SampleKeys(FloatKeys({{0, 0}, {1, 10}}, Ease::Smooth), 0.25f).As<float>() == doctest::Approx(1.5625f));
    CHECK(SampleKeys(FloatKeys({{0, 0}, {1, 10}}, Ease::In), 0.5f).As<float>() == doctest::Approx(2.5f));
    CHECK(SampleKeys(FloatKeys({{0, 0}, {1, 10}}, Ease::Out), 0.5f).As<float>() == doctest::Approx(7.5f));
    CHECK(SampleKeys(FloatKeys({{0, 0}, {1, 10}}, Ease::InOut), 0.5f).As<float>() == doctest::Approx(5.0f));
}

TEST_CASE("Vectors interpolate per component; bools and ints step") {
    std::vector<SampledKey> vec{{0, Value(Vector2{0, 10}), Ease::Linear}, {1, Value(Vector2{10, 20}), Ease::Linear}};
    Vector2 mid = SampleKeys(vec, 0.5f).As<Vector2>();
    CHECK(mid.x == doctest::Approx(5.0f));
    CHECK(mid.y == doctest::Approx(15.0f));

    std::vector<SampledKey> flag{{0, Value(false), Ease::Linear}, {1, Value(true), Ease::Linear}};
    CHECK(SampleKeys(flag, 0.9f) == Value(false));
    CHECK(SampleKeys(flag, 1.0f) == Value(true));
}

TEST_CASE("Wrap modes map elapsed time onto the timeline") {
    Timeline once = Parsed(R"(<Timeline duration="2" />)");
    CHECK(once.LocalTime(3.0f) == 2.0f);
    CHECK_FALSE(once.Finished(1.9f));
    CHECK(once.Finished(2.0f));

    Timeline loop = Parsed(R"(<Timeline duration="2" wrap="Loop" />)");
    CHECK(loop.LocalTime(2.5f) == doctest::Approx(0.5f));
    CHECK_FALSE(loop.Finished(100.0f));

    Timeline pingPong = Parsed(R"(<Timeline duration="2" wrap="PingPong" />)");
    CHECK(pingPong.LocalTime(1.5f) == doctest::Approx(1.5f));
    CHECK(pingPong.LocalTime(2.5f) == doctest::Approx(1.5f));
    CHECK(pingPong.LocalTime(4.5f) == doctest::Approx(0.5f));
    CHECK_FALSE(pingPong.Finished(100.0f));
}

TEST_CASE("Events fire once as elapsed time passes them") {
    Timeline t = Parsed(R"(
        <Timeline duration="2">
            <Event time="0" name="Start" />
            <Event time="1" name="Mid" />
            <Event time="2" name="End" />
        </Timeline>)");
    CHECK(Events(t, -1.0f, 0.5f) == std::vector<std::string>{"Start"});
    CHECK(Events(t, 0.5f, 1.0f) == std::vector<std::string>{"Mid"});
    CHECK(Events(t, 1.0f, 1.5f).empty());
    CHECK(Events(t, 1.5f, 3.0f) == std::vector<std::string>{"End"});
}

TEST_CASE("Looping timelines fire their events every pass; ping-pong on the way back too") {
    Timeline loop = Parsed(R"(<Timeline duration="1" wrap="Loop"><Event time="0.5" name="E" /></Timeline>)");
    CHECK(Events(loop, 0.0f, 2.6f).size() == 3);

    Timeline pingPong = Parsed(R"(<Timeline duration="1" wrap="PingPong"><Event time="0.25" name="E" /></Timeline>)");
    CHECK(Events(pingPong, 0.0f, 1.0f).size() == 1);  // 0.25 out
    CHECK(Events(pingPong, 1.0f, 2.0f).size() == 1);  // 1.75: 0.25 on the way back
    CHECK(Events(pingPong, 0.0f, 2.3f).size() == 3);  // and out again at 2.25
}

TEST_CASE("Timeline names the prefab its tracks are written against") {
    CHECK(Parsed(R"(<Timeline prefab="Prefabs/CardSlot.xml" />)").prefab == "Prefabs/CardSlot.xml");
    CHECK(Parsed(R"(<Timeline />)").prefab.empty());
}

namespace {

void CheckSame(const Timeline& a, const Timeline& b) {
    CHECK(a.prefab == b.prefab);
    CHECK(a.duration == b.duration);
    CHECK(a.wrap == b.wrap);
    REQUIRE(a.parameters.size() == b.parameters.size());
    for (size_t i = 0; i < a.parameters.size(); ++i) {
        CHECK(a.parameters[i].name == b.parameters[i].name);
        CHECK(a.parameters[i].type == b.parameters[i].type);
        CHECK(a.parameters[i].fallback == b.parameters[i].fallback);
    }
    REQUIRE(a.tracks.size() == b.tracks.size());
    for (size_t i = 0; i < a.tracks.size(); ++i) {
        CHECK(a.tracks[i].target == b.tracks[i].target);
        CHECK(a.tracks[i].component == b.tracks[i].component);
        CHECK(a.tracks[i].field == b.tracks[i].field);
        REQUIRE(a.tracks[i].keys.size() == b.tracks[i].keys.size());
        for (size_t k = 0; k < a.tracks[i].keys.size(); ++k) {
            CHECK(a.tracks[i].keys[k].time == b.tracks[i].keys[k].time);
            CHECK(a.tracks[i].keys[k].value == b.tracks[i].keys[k].value);
            CHECK(a.tracks[i].keys[k].ease == b.tracks[i].keys[k].ease);
        }
    }
    REQUIRE(a.events.size() == b.events.size());
    for (size_t i = 0; i < a.events.size(); ++i) {
        CHECK(a.events[i].time == b.events[i].time);
        CHECK(a.events[i].name == b.events[i].name);
    }
}

}  // namespace

TEST_CASE("A timeline written to XML reads back the same") {
    Timeline t = Parsed(R"(
        <Timeline prefab="Prefabs/CardSlot.xml" duration="2.5" wrap="PingPong">
            <Parameter name="StartX" type="float" />
            <Parameter name="Size" type="vec2" default="1 2" />
            <Track component="Transform" field="x">
                <Key time="0" value="$StartX" ease="Smooth" />
                <Key time="0.3967" value="1.198" ease="Step" />
                <Key time="1" value="10" />
            </Track>
            <Track target="Card/Frame" component="Material" field="Texture.uDissolve">
                <Key time="1.38" value="0" ease="InOut" />
            </Track>
            <Event time="0.78" name="Reveal" />
        </Timeline>)");
    std::string error;
    Timeline back;
    REQUIRE_MESSAGE(back.Parse(t.ToXml(), error), error);
    CheckSame(t, back);
}

TEST_CASE("A written timeline leaves out what's at its default") {
    const std::string xml = Parsed(R"(
        <Timeline>
            <Track component="Transform" field="x"><Key time="1" value="2" /></Track>
        </Timeline>)")
                                .ToXml();
    CHECK(xml.find("wrap=") == std::string::npos);
    CHECK(xml.find("target=") == std::string::npos);
    CHECK(xml.find("ease=") == std::string::npos);
    CHECK(xml.find("prefab=") == std::string::npos);
}

TEST_CASE("SetKey adds a track for a new field, and keys in time order") {
    Timeline t;
    t.SetKey("Card", "Transform", "x", 0.5f, "10");
    t.SetKey("Card", "Transform", "x", 0.25f, "5");
    REQUIRE(t.tracks.size() == 1);
    CHECK(t.tracks[0].target == "Card");
    REQUIRE(t.tracks[0].keys.size() == 2);
    CHECK(t.tracks[0].keys[0].value == "5");
    CHECK(t.tracks[0].keys[1].value == "10");
}

TEST_CASE("SetKey at a key's time replaces its value and keeps its ease") {
    Timeline t = Parsed(R"(
        <Timeline><Track component="Transform" field="x"><Key time="0.5" value="1" ease="Smooth" /></Track></Timeline>)");
    t.SetKey(".", "Transform", "x", 0.5f, "2");
    REQUIRE(t.tracks[0].keys.size() == 1);
    CHECK(t.tracks[0].keys[0].value == "2");
    CHECK(t.tracks[0].keys[0].ease == Ease::Smooth);
}

TEST_CASE("A key's text is the shortest that reads back as its value") {
    CHECK(ValueText(Value(0.25f)) == "0.25");
    CHECK(ValueText(Value(Vector2{1.5f, -2.0f})) == "1.5 -2");
    CHECK(ValueText(Value(true)) == "true");
    CHECK(ValueText(Value(3)) == "3");
}

TEST_CASE("Moving keys shifts them in time, keeps tracks in order and says where they went") {
    Timeline t = Parsed(R"(
        <Timeline>
            <Track component="Transform" field="x">
                <Key time="0" value="a" /><Key time="1" value="b" /><Key time="2" value="c" />
            </Track>
        </Timeline>)");
    auto moved = t.MoveKeys({{0, 0}}, 1.5f);
    const auto& keys = t.tracks[0].keys;
    REQUIRE(keys.size() == 3);
    CHECK(keys[0].value == "b");
    CHECK(keys[1].value == "a");
    CHECK(keys[1].time == 1.5f);
    REQUIRE(moved.size() == 1);
    CHECK(moved[0].track == 0);
    CHECK(moved[0].key == 1);
}

TEST_CASE("Keys can't move before the start, and a moved key replaces one it lands on") {
    Timeline t = Parsed(R"(
        <Timeline>
            <Track component="Transform" field="x"><Key time="0.5" value="a" /><Key time="1" value="b" /></Track>
        </Timeline>)");
    t.MoveKeys({{0, 1}}, -0.5f);
    REQUIRE(t.tracks[0].keys.size() == 1);
    CHECK(t.tracks[0].keys[0].value == "b");

    t.MoveKeys({{0, 0}}, -9.0f);
    CHECK(t.tracks[0].keys[0].time == 0.0f);
}

TEST_CASE("Removing keys takes out just those, leaving the track") {
    Timeline t = Parsed(R"(
        <Timeline>
            <Track component="Transform" field="x"><Key time="0" value="a" /><Key time="1" value="b" /></Track>
            <Track component="Transform" field="y"><Key time="0" value="c" /></Track>
        </Timeline>)");
    t.RemoveKeys({{0, 0}, {1, 0}});
    REQUIRE(t.tracks.size() == 2);
    REQUIRE(t.tracks[0].keys.size() == 1);
    CHECK(t.tracks[0].keys[0].value == "b");
    CHECK(t.tracks[1].keys.empty());
}
