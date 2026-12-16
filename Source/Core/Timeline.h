#pragma once

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "Core/Entity.h"
#include "Core/Value.h"

namespace tinyxml2 {
class XMLDocument;
class XMLElement;
}

namespace Elysium {

// How a key's stretch to the next key is shaped.
enum class Ease { Step, Linear, Smooth, In, Out, InOut };

// As written in a timeline file.
const char* EaseName(Ease ease);

// What a timeline does at its end: stops (holding its last values), restarts, or plays
// backwards to the start and out again.
enum class TimelineWrap { Once, Loop, PingPong };

using TimelineValues = std::map<std::string, Value>;

// A key's value is text, parsed for its field's type when the timeline plays, or "$Name"
// for a parameter.
struct TimelineKey {
    float time = 0.0f;
    std::string value;
    Ease ease = Ease::Linear;
};

// One field over time. `target` is a path of child names from the entity the timeline plays
// on ("." for that entity itself); `field` is a field's XML key, or "Layer.uniform" on a
// Material.
struct TimelineTrack {
    std::string target = ".";
    std::string component;
    std::string field;
    std::vector<TimelineKey> keys;  // by time
};

struct TimelineEvent {
    float time = 0.0f;
    std::string name;
};

struct TimelineParameter {
    std::string name;
    std::string type;  // a Value type name: "float", "vec2", ...
    std::optional<std::string> fallback;
};

// A key, by its track's index and its own within that track.
struct TimelineKeyRef {
    size_t track = 0;
    size_t key = 0;
    bool operator==(const TimelineKeyRef&) const = default;
};

// A canned sequence of field changes on an entity and its children (a .xml in Timelines/).
// TimelineSystem plays them, queued on a TimelineComponent.
struct Timeline {
    std::string prefab;  // what its tracks are written against, and what the editor plays it on
    float duration = 0.0f;  // the last key or event's time unless given
    TimelineWrap wrap = TimelineWrap::Once;
    std::vector<TimelineParameter> parameters;
    std::vector<TimelineTrack> tracks;
    std::vector<TimelineEvent> events;

    // False, with `error` set, if the file isn't a valid timeline.
    bool Load(const std::string& path, std::string& error);
    bool Parse(const std::string& xml, std::string& error);
    // Writes it as a timeline file, leaving out what's at its default. Comments in the file it
    // came from aren't kept.
    bool Save(const std::string& path, std::string& error) const;
    std::string ToXml() const;

    // Keys `value` at `time` on the track for that field, adding the track if there isn't one. A
    // key already at `time` takes the value and keeps its ease.
    void SetKey(const std::string& target, const std::string& component, const std::string& field, float time,
                const std::string& value);

    // Shifts `keys` by `delta` seconds (not before 0), keeping each track in time order. A moved
    // key landing on one that stayed replaces it. Returns where the moved keys are now.
    std::vector<TimelineKeyRef> MoveKeys(const std::vector<TimelineKeyRef>& keys, float delta);
    // Takes out `keys`; their tracks stay, even with none left.
    void RemoveKeys(const std::vector<TimelineKeyRef>& keys);

    // Every declared parameter's value: from `given`, else its default. False if one is
    // missing or the wrong type, or `given` names one that isn't declared.
    bool ResolveParameters(const TimelineValues& given, TimelineValues& out, std::string& error) const;

    // Where `elapsed` seconds of play is on the timeline, by its wrap.
    float LocalTime(float elapsed) const;
    bool Finished(float elapsed) const;
    // Each event play passes going from `from` to `to` elapsed seconds: after `from`, up to and
    // including `to`.
    void ForEachEvent(float from, float to, const std::function<void(const TimelineEvent&)>& visit) const;

   private:
    bool Read(tinyxml2::XMLElement* root, std::string& error);
    void Write(tinyxml2::XMLDocument& doc) const;
};

struct SampledKey {
    float time = 0.0f;
    Value value;
    Ease ease = Ease::Linear;
};

// A key's text as a Value of `type`, substituting "$Name" from `parameters`.
std::optional<Value> ResolveKeyValue(const std::string& text, const std::string& type, const TimelineValues& parameters,
                                     std::string& error);

// The Value type a track's keys hold ("float", "vec4", ...): its field's, or for a material
// uniform, as its first key is written. Empty if it isn't a field a timeline can play.
std::string TrackValueType(const TimelineTrack& track, const TimelineValues& parameters);

// The keys' value at `time`. Floats and vectors interpolate; bools and ints step.
Value SampleKeys(const std::vector<SampledKey>& keys, float time);

// A track, bound to the field it writes. It holds the target's path rather than its Entity:
// ids are reused, and a cloned entity's timeline must play on the clone's own children.
struct TimelineChannel {
    std::string target;
    std::vector<SampledKey> keys;
    std::function<void(World&, Entity, const Value&)> write;
};

// Binds each of `timeline`'s tracks to the field it writes on `root` or a child of it, with
// `given` parameters. False, with `error` set, if a parameter, child or field is wrong.
bool BindTimeline(World& world, Entity root, const Timeline& timeline, const TimelineValues& given,
                  std::vector<TimelineChannel>& channels, std::string& error);

// A field a track could key, as a track addresses it, with its value.
struct TimelineField {
    std::string target;
    std::string component;
    std::string field;
    Value value;
};

// Every field a timeline could play on `root` and its named children: reflected fields of a
// type it can play, and the uniforms set on material layers.
std::vector<TimelineField> SampleFields(World& world, Entity root);
// The fields of `after` whose value differs from the same field in `before`.
std::vector<TimelineField> ChangedFields(const std::vector<TimelineField>& before, const std::vector<TimelineField>& after);
// A key's text for `value`: numbers in their shortest exact form, space separated.
std::string ValueText(const Value& value);

// Writes every channel's value at `time` (on the timeline: wrapped already) to its target
// under `root`, found afresh. A target that's gone is skipped.
void ApplyChannels(World& world, Entity root, const std::vector<TimelineChannel>& channels, float time);

}  // namespace Elysium
