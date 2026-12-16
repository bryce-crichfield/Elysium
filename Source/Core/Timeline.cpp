#include "Core/Timeline.h"

#include <tinyxml2.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>

#include "Core/ComponentRegistry.h"
#include "Core/Components/MaterialComponent.h"

namespace Elysium {

namespace {

std::string Attr(tinyxml2::XMLElement* el, const char* name) {
    const char* value = el->Attribute(name);
    return value ? value : "";
}

std::optional<Ease> ParseEase(const std::string& name) {
    if (name.empty() || name == "Linear")
        return Ease::Linear;
    if (name == "Step")
        return Ease::Step;
    if (name == "Smooth")
        return Ease::Smooth;
    if (name == "In")
        return Ease::In;
    if (name == "Out")
        return Ease::Out;
    if (name == "InOut")
        return Ease::InOut;
    return std::nullopt;
}

std::optional<TimelineWrap> ParseWrap(const std::string& name) {
    if (name.empty() || name == "Once")
        return TimelineWrap::Once;
    if (name == "Loop")
        return TimelineWrap::Loop;
    if (name == "PingPong")
        return TimelineWrap::PingPong;
    return std::nullopt;
}

const char* WrapName(TimelineWrap wrap) {
    switch (wrap) {
        case TimelineWrap::Once:
            return "Once";
        case TimelineWrap::Loop:
            return "Loop";
        case TimelineWrap::PingPong:
            return "PingPong";
    }
    return "Once";
}

// The shortest text that reads back as `value`, so a hand-written 0.3967 stays 0.3967.
std::string FloatText(float value) {
    char text[32];
    for (int precision = 6; precision <= 9; ++precision) {
        snprintf(text, sizeof(text), "%.*g", precision, value);
        if (std::strtof(text, nullptr) == value)
            break;
    }
    return text;
}

bool IsValueType(const std::string& type) {
    return type == "bool" || type == "int" || type == "float" || type == "vec2" || type == "vec3" || type == "vec4";
}

float ApplyEase(Ease ease, float k) {
    switch (ease) {
        case Ease::Step:
            return 0.0f;
        case Ease::Linear:
            return k;
        case Ease::Smooth:
            return k * k * (3.0f - 2.0f * k);
        case Ease::In:
            return k * k;
        case Ease::Out:
            return 1.0f - (1.0f - k) * (1.0f - k);
        case Ease::InOut:
            return k < 0.5f ? 2.0f * k * k : 1.0f - 2.0f * (1.0f - k) * (1.0f - k);
    }
    return k;
}

float Lerp(float a, float b, float k) {
    return a + (b - a) * k;
}

Value Lerp(const Value& a, const Value& b, float k) {
    if (!a.SameType(b))
        return k < 1.0f ? a : b;
    if (a.Is<float>())
        return Value(Lerp(a.As<float>(), b.As<float>(), k));
    if (a.Is<Vector2>()) {
        Vector2 u = a.As<Vector2>(), v = b.As<Vector2>();
        return Value(Vector2{Lerp(u.x, v.x, k), Lerp(u.y, v.y, k)});
    }
    if (a.Is<Vector3>()) {
        Vector3 u = a.As<Vector3>(), v = b.As<Vector3>();
        return Value(Vector3{Lerp(u.x, v.x, k), Lerp(u.y, v.y, k), Lerp(u.z, v.z, k)});
    }
    if (a.Is<Vector4>()) {
        Vector4 u = a.As<Vector4>(), v = b.As<Vector4>();
        return Value(Vector4{Lerp(u.x, v.x, k), Lerp(u.y, v.y, k), Lerp(u.z, v.z, k), Lerp(u.w, v.w, k)});
    }
    return k < 1.0f ? a : b;
}

using Writer = std::function<void(World&, Entity, const Value&)>;

std::string ValueTypeOf(FieldType type) {
    switch (type) {
        case FieldType::Bool:
            return "bool";
        case FieldType::Int:
        case FieldType::Choice:
            return "int";
        case FieldType::Float:
            return "float";
        case FieldType::Vector2:
            return "vec2";
        case FieldType::Color:
            return "vec4";
        default:
            return "";
    }
}

std::string InferValueType(const std::string& text, const TimelineValues& parameters) {
    if (!text.empty() && text[0] == '$') {
        auto it = parameters.find(text.substr(1));
        return it == parameters.end() ? "" : it->second.TypeName();
    }

    if (text == "true" || text == "false")
        return "bool";

    int count = 0;
    for (const char* p = text.c_str(); *p;) {
        char* end = nullptr;
        std::strtof(p, &end);
        if (end == p) {
            ++p;
            continue;
        }
        ++count;
        p = end;
    }

    static const char* kTypes[] = {"", "float", "vec2", "vec3", "vec4"};
    return count >= 1 && count <= 4 ? kTypes[count] : "";
}

bool NameMatches(const std::string& name, const std::string& segment) {
    // A spawned prefab's entities are named "<instance>::<name>".
    const std::string suffix = "::" + segment;
    return name == segment ||
           (name.size() > suffix.size() && name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0);
}

std::optional<Entity> FindTarget(World& world, Entity root, const std::string& path) {
    Entity at = root;
    size_t start = 0;
    while (start <= path.size()) {
        size_t slash = path.find('/', start);
        const std::string segment = path.substr(start, slash == std::string::npos ? std::string::npos : slash - start);
        if (!segment.empty() && segment != ".") {
            std::optional<Entity> next;
            for (Entity child : world.GetChildren(at)) {
                if (NameMatches(world.GetEntityName(child), segment)) {
                    next = child;
                    break;
                }
            }
            if (!next)
                return std::nullopt;
            at = *next;
        }
        if (slash == std::string::npos)
            break;
        start = slash + 1;
    }
    return at;
}

Writer FieldWriter(const FieldInfo& field, const ComponentRegistry::XmlComponentOps& ops) {
    auto get = ops.get;
    auto address = field.address;
    const FieldType type = field.type;
    return [get, address, type](World& world, Entity entity, const Value& value) {
        void* component = get(&world, entity);
        if (!component)
            return;
        void* at = address(component);

        switch (type) {
            case FieldType::Bool:
                if (value.Is<bool>())
                    *static_cast<bool*>(at) = value.As<bool>();
                break;
            case FieldType::Int:
            case FieldType::Choice:
                if (value.Is<int>())
                    *static_cast<int*>(at) = value.As<int>();
                break;
            case FieldType::Float:
                if (value.Is<float>())
                    *static_cast<float*>(at) = value.As<float>();
                break;
            case FieldType::Vector2:
                if (value.Is<Vector2>())
                    *static_cast<Vector2*>(at) = value.As<Vector2>();
                break;
            case FieldType::Color:
                if (value.Is<Vector4>()) {
                    Vector4 c = value.As<Vector4>();
                    auto channel = [](float f) { return (unsigned char)std::clamp(f * 255.0f + 0.5f, 0.0f, 255.0f); };
                    *static_cast<Color*>(at) = Color{channel(c.x), channel(c.y), channel(c.z), channel(c.w)};
                }
                break;
            default:
                break;
        }
    };
}

bool IsUniformTrack(const TimelineTrack& track) {
    return (track.component == "Material" || track.component == "MaterialComponent") &&
           track.field.find('.') != std::string::npos;
}

const ComponentRegistry::XmlComponentOps* FieldOps(const std::string& component) {
    auto& registry = ComponentRegistry::Instance();
    const auto* ops = registry.GetXmlOps(component);
    return ops ? ops : registry.GetXmlOps(registry.GetXmlTag(component));
}

Value ReadField(const FieldInfo& field, void* component) {
    void* at = field.address(component);
    switch (field.type) {
        case FieldType::Bool:
            return Value(*static_cast<bool*>(at));
        case FieldType::Int:
        case FieldType::Choice:
            return Value(*static_cast<int*>(at));
        case FieldType::Vector2:
            return Value(*static_cast<Vector2*>(at));
        case FieldType::Color:
            return Value(*static_cast<Color*>(at));
        default:
            return Value(*static_cast<float*>(at));
    }
}

Writer UniformWriter(const std::string& layer, const std::string& uniform) {
    return [layer, uniform](World& world, Entity entity, const Value& value) {
        if (!world.HasComponent<MaterialComponent>(entity))
            return;
        for (MaterialLayer& l : world.GetComponent<MaterialComponent>(entity).layers) {
            if (l.material == layer) {
                l.overrides[uniform] = value;
                return;
            }
        }
    };
}

}  // namespace

bool Timeline::Load(const std::string& path, std::string& error) {
    tinyxml2::XMLDocument doc;
    if (doc.LoadFile(path.c_str()) != tinyxml2::XML_SUCCESS) {
        error = "can't read " + path;
        return false;
    }
    return Read(doc.RootElement(), error);
}

bool Timeline::Save(const std::string& path, std::string& error) const {
    tinyxml2::XMLDocument doc;
    Write(doc);
    if (doc.SaveFile(path.c_str()) != tinyxml2::XML_SUCCESS) {
        error = "can't write " + path;
        return false;
    }
    return true;
}

std::string Timeline::ToXml() const {
    tinyxml2::XMLDocument doc;
    Write(doc);

    tinyxml2::XMLPrinter printer;
    doc.Print(&printer);
    return printer.CStr();
}

void Timeline::Write(tinyxml2::XMLDocument& doc) const {
    tinyxml2::XMLElement* root = doc.NewElement("Timeline");
    doc.InsertEndChild(root);
    if (!prefab.empty())
        root->SetAttribute("prefab", prefab.c_str());

    float last = 0.0f;
    for (const auto& track : tracks) {
        for (const auto& key : track.keys)
            last = std::max(last, key.time);
    }
    for (const auto& event : events)
        last = std::max(last, event.time);

    if (duration != last)
        root->SetAttribute("duration", FloatText(duration).c_str());
    if (wrap != TimelineWrap::Once)
        root->SetAttribute("wrap", WrapName(wrap));

    for (const auto& param : parameters) {
        tinyxml2::XMLElement* el = root->InsertNewChildElement("Parameter");
        el->SetAttribute("name", param.name.c_str());
        el->SetAttribute("type", param.type.c_str());
        if (param.fallback)
            el->SetAttribute("default", param.fallback->c_str());
    }

    for (const auto& track : tracks) {
        tinyxml2::XMLElement* el = root->InsertNewChildElement("Track");
        if (track.target != ".")
            el->SetAttribute("target", track.target.c_str());
        el->SetAttribute("component", track.component.c_str());
        el->SetAttribute("field", track.field.c_str());

        for (const auto& key : track.keys) {
            tinyxml2::XMLElement* keyEl = el->InsertNewChildElement("Key");
            keyEl->SetAttribute("time", FloatText(key.time).c_str());
            keyEl->SetAttribute("value", key.value.c_str());
            if (key.ease != Ease::Linear)
                keyEl->SetAttribute("ease", EaseName(key.ease));
        }
    }

    for (const auto& event : events) {
        tinyxml2::XMLElement* el = root->InsertNewChildElement("Event");
        el->SetAttribute("time", FloatText(event.time).c_str());
        el->SetAttribute("name", event.name.c_str());
    }
}

bool Timeline::Parse(const std::string& xml, std::string& error) {
    tinyxml2::XMLDocument doc;
    if (doc.Parse(xml.c_str()) != tinyxml2::XML_SUCCESS) {
        error = doc.ErrorStr();
        return false;
    }
    return Read(doc.RootElement(), error);
}

bool Timeline::Read(tinyxml2::XMLElement* root, std::string& error) {
    *this = Timeline{};
    if (!root || std::string(root->Name()) != "Timeline") {
        error = "the root element must be <Timeline>";
        return false;
    }

    auto parsedWrap = ParseWrap(Attr(root, "wrap"));
    if (!parsedWrap) {
        error = "unknown wrap \"" + Attr(root, "wrap") + "\"";
        return false;
    }

    wrap = *parsedWrap;
    prefab = Attr(root, "prefab");

    float last = 0.0f;
    for (auto* el = root->FirstChildElement(); el; el = el->NextSiblingElement()) {
        const std::string tag = el->Name();
        if (tag == "Parameter") {
            TimelineParameter param{Attr(el, "name"), Attr(el, "type"), std::nullopt};
            if (param.name.empty()) {
                error = "a <Parameter> has no name";
                return false;
            }
            if (!IsValueType(param.type)) {
                error = "parameter " + param.name + " has unknown type \"" + param.type + "\"";
                return false;
            }
            if (const char* fallback = el->Attribute("default"))
                param.fallback = fallback;
            parameters.push_back(std::move(param));
        } else if (tag == "Track") {
            TimelineTrack track;
            if (const char* target = el->Attribute("target"))
                track.target = target;
            track.component = Attr(el, "component");
            track.field = Attr(el, "field");
            if (track.component.empty() || track.field.empty()) {
                error = "a <Track> needs a component and a field";
                return false;
            }

            for (auto* keyEl = el->FirstChildElement("Key"); keyEl; keyEl = keyEl->NextSiblingElement("Key")) {
                TimelineKey key{keyEl->FloatAttribute("time"), Attr(keyEl, "value"), Ease::Linear};
                auto ease = ParseEase(Attr(keyEl, "ease"));
                if (!ease) {
                    error = "unknown ease \"" + Attr(keyEl, "ease") + "\"";
                    return false;
                }
                if (key.time < 0.0f) {
                    error = "a key's time is negative";
                    return false;
                }
                key.ease = *ease;
                last = std::max(last, key.time);
                track.keys.push_back(std::move(key));
            }

            std::stable_sort(track.keys.begin(), track.keys.end(),
                             [](const TimelineKey& a, const TimelineKey& b) { return a.time < b.time; });
            tracks.push_back(std::move(track));
        } else if (tag == "Event") {
            TimelineEvent event{el->FloatAttribute("time"), Attr(el, "name")};
            if (event.time < 0.0f) {
                error = "event " + event.name + "'s time is negative";
                return false;
            }
            last = std::max(last, event.time);
            events.push_back(std::move(event));
        }
    }

    for (const auto& track : tracks) {
        for (const auto& key : track.keys) {
            if (key.value.empty() || key.value[0] != '$')
                continue;
            const std::string name = key.value.substr(1);
            bool declared = std::any_of(parameters.begin(), parameters.end(),
                                        [&](const TimelineParameter& p) { return p.name == name; });
            if (!declared) {
                error = "a key uses undeclared parameter " + name;
                return false;
            }
        }
    }

    duration = root->FloatAttribute("duration", last);
    return true;
}

bool Timeline::ResolveParameters(const TimelineValues& given, TimelineValues& out, std::string& error) const {
    out.clear();
    for (const auto& [name, value] : given) {
        bool declared = std::any_of(parameters.begin(), parameters.end(),
                                    [&](const TimelineParameter& p) { return p.name == name; });
        if (!declared) {
            error = "no parameter " + name;
            return false;
        }
    }

    for (const auto& param : parameters) {
        auto it = given.find(param.name);
        if (it == given.end()) {
            if (!param.fallback) {
                error = "parameter " + param.name + " isn't given";
                return false;
            }
            out[param.name] = Value::FromString(param.type, *param.fallback);
            continue;
        }

        Value value = it->second;
        if (param.type == "int" && value.Is<float>())
            value = Value((int)std::lround(value.As<float>()));
        if (value.TypeName() != param.type) {
            error = "parameter " + param.name + " is " + param.type + ", given " + value.TypeName();
            return false;
        }
        out[param.name] = value;
    }

    return true;
}

float Timeline::LocalTime(float elapsed) const {
    if (duration <= 0.0f)
        return 0.0f;
    switch (wrap) {
        case TimelineWrap::Once:
            return std::clamp(elapsed, 0.0f, duration);
        case TimelineWrap::Loop:
            return std::fmod(std::max(elapsed, 0.0f), duration);
        case TimelineWrap::PingPong: {
            float t = std::fmod(std::max(elapsed, 0.0f), 2.0f * duration);
            return t <= duration ? t : 2.0f * duration - t;
        }
    }
    return elapsed;
}

bool Timeline::Finished(float elapsed) const {
    // A looping timeline with no length would never get anywhere: it ends like Once.
    return (wrap == TimelineWrap::Once || duration <= 0.0f) && elapsed >= duration;
}

void Timeline::ForEachEvent(float from, float to, const std::function<void(const TimelineEvent&)>& visit) const {
    if (wrap == TimelineWrap::Once || duration <= 0.0f) {
        for (const auto& event : events) {
            if (event.time > from && event.time <= to)
                visit(event);
        }
        return;
    }

    // Each event sits at fixed places in every period: once a loop; out and back a ping-pong.
    const float period = wrap == TimelineWrap::Loop ? duration : 2.0f * duration;
    for (const auto& event : events) {
        std::vector<float> places{event.time};
        if (wrap == TimelineWrap::PingPong && event.time > 0.0f && event.time < duration) {
            places.push_back(2.0f * duration - event.time);
        }

        for (float place : places) {
            for (float n = std::ceil((from - place) / period); place + n * period <= to; n += 1.0f) {
                if (place + n * period > from)
                    visit(event);
            }
        }
    }
}

const char* EaseName(Ease ease) {
    switch (ease) {
        case Ease::Step:
            return "Step";
        case Ease::Linear:
            return "Linear";
        case Ease::Smooth:
            return "Smooth";
        case Ease::In:
            return "In";
        case Ease::Out:
            return "Out";
        case Ease::InOut:
            return "InOut";
    }
    return "Linear";
}

std::optional<Value> ResolveKeyValue(const std::string& text, const std::string& type, const TimelineValues& parameters, std::string& error) {
    if (text.empty() || text[0] != '$')
        return Value::FromString(type, text);

    const std::string name = text.substr(1);
    auto it = parameters.find(name);
    if (it == parameters.end()) {
        error = "parameter " + name + " isn't set";
        return std::nullopt;
    }
    if (it->second.TypeName() != type) {
        error = "parameter " + name + " is " + it->second.TypeName() + ", the field is " + type;
        return std::nullopt;
    }
    return it->second;
}

Value SampleKeys(const std::vector<SampledKey>& keys, float time) {
    if (keys.empty())
        return Value();
    if (time <= keys.front().time)
        return keys.front().value;

    for (size_t i = 0; i + 1 < keys.size(); ++i) {
        const SampledKey& a = keys[i];
        const SampledKey& b = keys[i + 1];
        if (time >= b.time)
            continue;

        const float span = b.time - a.time;
        const float k = span > 0.0f ? (time - a.time) / span : 1.0f;
        return Lerp(a.value, b.value, ApplyEase(a.ease, k));
    }

    return keys.back().value;
}

bool BindTimeline(World& world, Entity root, const Timeline& timeline, const TimelineValues& given, std::vector<TimelineChannel>& channels, std::string& error) {
    auto fail = [&](const std::string& reason) {
        error = reason;
        return false;
    };

    TimelineValues parameters;
    if (!timeline.ResolveParameters(given, parameters, error))
        return false;

    auto& registry = ComponentRegistry::Instance();
    channels.clear();
    for (const TimelineTrack& track : timeline.tracks) {
        if (track.keys.empty())
            continue;
        if (!FindTarget(world, root, track.target))
            return fail("no child " + track.target);

        TimelineChannel channel;
        channel.target = track.target;
        const std::string type = TrackValueType(track, parameters);
        if (type.empty())
            return fail("can't play " + track.component + "." + track.field);

        if (IsUniformTrack(track)) {
            const size_t dot = track.field.find('.');
            channel.write = UniformWriter(track.field.substr(0, dot), track.field.substr(dot + 1));
        } else {
            channel.write = FieldWriter(*registry.FindField(track.component, track.field), *FieldOps(track.component));
        }

        for (const TimelineKey& key : track.keys) {
            std::optional<Value> value = ResolveKeyValue(key.value, type, parameters, error);
            if (!value)
                return false;
            channel.keys.push_back({key.time, *value, key.ease});
        }
        channels.push_back(std::move(channel));
    }

    return true;
}

std::string TrackValueType(const TimelineTrack& track, const TimelineValues& parameters) {
    if (IsUniformTrack(track))
        return track.keys.empty() ? "" : InferValueType(track.keys.front().value, parameters);

    const FieldInfo* field = ComponentRegistry::Instance().FindField(track.component, track.field);
    return field && FieldOps(track.component) ? ValueTypeOf(field->type) : "";
}

std::vector<TimelineKeyRef> Timeline::MoveKeys(const std::vector<TimelineKeyRef>& keys, float delta) {
    std::vector<TimelineKeyRef> moved;
    for (size_t t = 0; t < tracks.size(); ++t) {
        std::set<size_t> picked;
        for (const auto& ref : keys) {
            if (ref.track == t && ref.key < tracks[t].keys.size())
                picked.insert(ref.key);
        }
        if (picked.empty())
            continue;

        std::vector<std::pair<TimelineKey, bool>> items;
        std::set<float> landed;
        for (size_t k = 0; k < tracks[t].keys.size(); ++k) {
            TimelineKey key = tracks[t].keys[k];
            const bool moves = picked.count(k) > 0;
            if (moves) {
                key.time = std::max(0.0f, key.time + delta);
                landed.insert(key.time);
            }
            items.emplace_back(std::move(key), moves);
        }
        std::erase_if(items, [&](const auto& item) { return !item.second && landed.count(item.first.time); });
        std::stable_sort(items.begin(), items.end(), [](const auto& a, const auto& b) { return a.first.time < b.first.time; });

        tracks[t].keys.clear();
        for (auto& [key, moves] : items) {
            if (moves)
                moved.push_back({t, tracks[t].keys.size()});
            tracks[t].keys.push_back(std::move(key));
        }
    }

    return moved;
}

void Timeline::RemoveKeys(const std::vector<TimelineKeyRef>& keys) {
    for (size_t t = 0; t < tracks.size(); ++t) {
        std::set<size_t, std::greater<>> picked;
        for (const auto& ref : keys) {
            if (ref.track == t && ref.key < tracks[t].keys.size())
                picked.insert(ref.key);
        }

        for (size_t k : picked)
            tracks[t].keys.erase(tracks[t].keys.begin() + k);
    }
}

void Timeline::SetKey(const std::string& target, const std::string& component, const std::string& field, float time, const std::string& value) {
    auto track = std::find_if(tracks.begin(), tracks.end(), [&](const TimelineTrack& t) {
        return t.target == target && t.component == component && t.field == field;
    });
    if (track == tracks.end()) {
        tracks.push_back(TimelineTrack{target, component, field, {}});
        track = tracks.end() - 1;
    }

    auto at = std::lower_bound(track->keys.begin(), track->keys.end(), time,
                               [](const TimelineKey& key, float t) { return key.time < t; });
    if (at != track->keys.end() && at->time == time)
        at->value = value;
    else
        track->keys.insert(at, TimelineKey{time, value, Ease::Linear});
}

std::vector<TimelineField> SampleFields(World& world, Entity root) {
    auto& registry = ComponentRegistry::Instance();
    std::vector<TimelineField> out;
    auto sample = [&](Entity entity, const std::string& target) {
        for (const auto& [name, type] : registry.GetComponentTypes()) {
            const FieldList* fields = registry.GetFields(name);
            const auto* ops = registry.GetXmlOps(registry.GetXmlTag(name));
            void* component = fields && ops ? ops->get(&world, entity) : nullptr;
            if (!component)
                continue;
            for (const FieldInfo& field : *fields) {
                if (!field.Serialized() || ValueTypeOf(field.type).empty())
                    continue;
                out.push_back({target, name, field.key, ReadField(field, component)});
            }
        }

        if (world.HasComponent<MaterialComponent>(entity)) {
            std::set<std::string> seen;  // tracks address a material's first layer of its name
            for (const MaterialLayer& layer : world.GetComponent<MaterialComponent>(entity).layers) {
                if (!seen.insert(layer.material).second)
                    continue;
                for (const auto& [uniform, value] : layer.overrides) {
                    out.push_back({target, "Material", layer.material + "." + uniform, value});
                }
            }
        }
    };

    std::function<void(Entity, const std::string&)> visit = [&](Entity entity, const std::string& target) {
        sample(entity, target);

        for (Entity child : world.GetChildren(entity)) {
            std::string name = world.GetEntityName(child);
            if (name.empty())
                continue;
            if (size_t ns = name.rfind("::"); ns != std::string::npos)
                name = name.substr(ns + 2);
            visit(child, target == "." ? name : target + "/" + name);
        }
    };

    visit(root, ".");
    return out;
}

std::vector<TimelineField> ChangedFields(const std::vector<TimelineField>& before, const std::vector<TimelineField>& after) {
    std::map<std::tuple<std::string, std::string, std::string>, const Value*> was;
    for (const auto& f : before)
        was[{f.target, f.component, f.field}] = &f.value;

    std::vector<TimelineField> changed;
    for (const auto& f : after) {
        auto it = was.find({f.target, f.component, f.field});
        if (it != was.end() && !(*it->second == f.value))
            changed.push_back(f);
    }

    return changed;
}

std::string ValueText(const Value& value) {
    if (value.Is<bool>())
        return value.As<bool>() ? "true" : "false";
    if (value.Is<int>())
        return std::to_string(value.As<int>());

    std::vector<float> parts;
    if (value.Is<float>())
        parts = {value.As<float>()};
    else if (value.Is<Vector2>())
        parts = {value.As<Vector2>().x, value.As<Vector2>().y};
    else if (value.Is<Vector3>())
        parts = {value.As<Vector3>().x, value.As<Vector3>().y, value.As<Vector3>().z};
    else
        parts = {value.As<Vector4>().x, value.As<Vector4>().y, value.As<Vector4>().z, value.As<Vector4>().w};

    std::string text;
    for (float part : parts)
        text += (text.empty() ? "" : " ") + FloatText(part);
    return text;
}

void ApplyChannels(World& world, Entity root, const std::vector<TimelineChannel>& channels, float time) {
    for (const TimelineChannel& channel : channels) {
        if (std::optional<Entity> target = FindTarget(world, root, channel.target)) {
            channel.write(world, *target, SampleKeys(channel.keys, time));
        }
    }
}

}  // namespace Elysium
