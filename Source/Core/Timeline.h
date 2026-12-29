#pragma once

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "Core/Entity.h"
#include "Core/Path.h"
#include "Core/Value.h"

namespace tinyxml2 {
class XMLDocument;
class XMLElement;
}  // namespace tinyxml2

namespace Elysium {

enum class Ease {
    Step,
    Linear,
    Smooth,
    In,
    Out,
    InOut,
};
const char* EaseName(Ease ease);

enum class TimelineWrap {
    Once,
    Loop,
    PingPong,
};

using TimelineValues = std::map<std::string, Value>;

// `value` is text, parsed for the field's type at bind time, or "$Name" for a parameter.
struct TimelineKey {
    float time = 0.0f;
    std::string value;
    Ease ease = Ease::Linear;
};

// `target` is a path of child names from the timeline's root ("." for the root). `field` is the
// field's XML key, or "Layer.uniform" on a Material.
struct TimelineTrack {
    std::string target = ".";
    std::string component;
    std::string field;
    std::vector<TimelineKey> keys;
};

struct TimelineEvent {
    float time = 0.0f;
    std::string name;
};

struct TimelineParameter {
    std::string name;
    std::string type;
    std::optional<std::string> fallback;
};

struct TimelineKeyRef {
    size_t track = 0;
    size_t key = 0;
    bool operator==(const TimelineKeyRef&) const = default;
};

struct Timeline {
    std::string prefab;
    float duration = 0.0f;  // the last key or event's time unless given
    TimelineWrap wrap = TimelineWrap::Once;
    std::vector<TimelineParameter> parameters;
    std::vector<TimelineTrack> tracks;
    std::vector<TimelineEvent> events;

    bool Load(const Path& path, std::string& error);
    bool Parse(const std::string& xml, std::string& error);
    bool Save(const std::string& path, std::string& error) const;  // drops comments
    std::string ToXml() const;

    // Keys a field at `time`, adding its track if needed: how recording and Add Track write.
    void SetKey(const std::string& target, const std::string& component, const std::string& field, float time, const std::string& value);
    // Retimes keys and returns where sorting put them; a key landing on another replaces it.
    std::vector<TimelineKeyRef> MoveKeys(const std::vector<TimelineKeyRef>& keys, float delta);
    void RemoveKeys(const std::vector<TimelineKeyRef>& keys);

    // Fills every parameter from `given` or its default, failing at start on a typo or gap.
    bool ResolveParameters(const TimelineValues& given, TimelineValues& out, std::string& error) const;
    float ContentEnd() const;  // the last key or event's time
    float LocalTime(float elapsed) const;
    bool Finished(float elapsed) const;
    // Visits the events play passed in (from, to] of elapsed time, once per pass when looping.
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

// Turns a key's text into a typed value, substituting "$Param" from the resolved parameters.
std::optional<Value> ResolveKeyValue(const std::string& text, const std::string& type, const TimelineValues& parameters, std::string& error);
// The type a track's keys hold: its field's, or for a uniform, inferred from its first key.
std::string TrackValueType(const TimelineTrack& track, const TimelineValues& parameters);
Value SampleKeys(const std::vector<SampledKey>& keys, float time);

// Holds the target's path, not its Entity: ids are reused, and a clone must play on its own children.
struct TimelineChannel {
    std::string target;
    std::vector<SampledKey> keys;
    std::function<void(World&, Entity, const Value&)> write;
};

// Resolves every track's field and key values once at start, so each frame only samples and writes.
bool BindTimeline(World& world, Entity root, const Timeline& timeline, const TimelineValues& given, std::vector<TimelineChannel>& channels, std::string& error);
// Writes each channel's value at `time`, finding targets by path each call so none go stale.
void ApplyChannels(World& world, Entity root, const std::vector<TimelineChannel>& channels, float time);

struct TimelineField {
    std::string target;
    std::string component;
    std::string field;
    Value value;
};

// Snapshots every keyable field under `root`, addressed like tracks; recording diffs two of these.
std::vector<TimelineField> SampleFields(World& world, Entity root);
std::vector<TimelineField> ChangedFields(const std::vector<TimelineField>& before, const std::vector<TimelineField>& after);
std::string ValueText(const Value& value);

}  // namespace Elysium
