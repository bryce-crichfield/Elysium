#include "Core/Particles.h"

#include <algorithm>
#include <cmath>
#include <sstream>

#include "Core/Xml.h"

namespace Elysium {

namespace {

constexpr size_t kMaxParticlesPerEmitter = 4096;

void Advance(const ParticleEmitter& emitter, Particle& p, float deltaTime) {
    p.age += deltaTime;
    p.velocity.y -= emitter.gravity * deltaTime;
    const float kept = std::exp(-emitter.drag * deltaTime);
    p.velocity = {p.velocity.x * kept, p.velocity.y * kept, p.velocity.z * kept};
    p.position.x += p.velocity.x * deltaTime;
    p.position.y += p.velocity.y * deltaTime;
    p.position.z += p.velocity.z * deltaTime;
}

// Each reader leaves `out` at its default when the attribute is missing.

bool ReadNumber(tinyxml2::XMLElement* el, const char* name, float& out, std::string& error) {
    if (el->QueryFloatAttribute(name, &out) != tinyxml2::XML_WRONG_ATTRIBUTE_TYPE)
        return true;
    error = std::string(name) + "=\"" + el->Attribute(name) + "\" isn't a number";
    return false;
}

bool ReadRange(tinyxml2::XMLElement* el, const char* name, ParticleRange& out, std::string& error) {
    const char* text = el->Attribute(name);
    if (!text)
        return true;
    std::istringstream in(text);
    ParticleRange range;
    bool ok = bool(in >> range.min);
    range.max = range.min;
    if (ok && !(in >> std::ws).eof())
        ok = bool(in >> range.max) && (in >> std::ws).eof();
    if (!ok || range.max < range.min) {
        error = std::string(name) + "=\"" + text + "\" isn't a number or a \"min max\" pair";
        return false;
    }
    out = range;
    return true;
}

bool ReadColor(tinyxml2::XMLElement* el, const char* name, Color& out, std::string& error) {
    const char* attribute = el->Attribute(name);
    if (!attribute)
        return true;
    const std::string text = attribute;
    if ((text.size() != 7 && text.size() != 9) || text[0] != '#' ||
        text.find_first_not_of("0123456789abcdefABCDEF", 1) != std::string::npos) {
        error = std::string(name) + "=\"" + text + "\" isn't a color (#RRGGBB or #RRGGBBAA)";
        return false;
    }
    out = ParseHexColor(text);
    return true;
}

bool ReadEmitter(tinyxml2::XMLElement* el, ParticleEmitter& out, std::string& error) {
    if (const char* name = el->Attribute("name"))
        out.name = name;
    if (const char* texture = el->Attribute("texture"))
        out.texture = texture;

    if (const char* attribute = el->Attribute("blend")) {
        const std::string blend = attribute;
        if (blend != "Alpha" && blend != "Additive") {
            error = "unknown blend \"" + blend + "\" (Alpha or Additive)";
            return false;
        }
        out.blend = blend == "Additive" ? BlendMode::Additive : BlendMode::Alpha;
    }
    if (el->QueryIntAttribute("burst", &out.burst) == tinyxml2::XML_WRONG_ATTRIBUTE_TYPE) {
        error = "burst isn't a whole number";
        return false;
    }

    if (!ReadNumber(el, "rate", out.rate, error) || !ReadNumber(el, "radius", out.radius, error) ||
        !ReadRange(el, "lifetime", out.lifetime, error) || !ReadRange(el, "speed", out.speed, error) ||
        !ReadNumber(el, "spread", out.spread, error) || !ReadNumber(el, "gravity", out.gravity, error) ||
        !ReadNumber(el, "drag", out.drag, error) || !ReadNumber(el, "startSize", out.startSize, error) ||
        !ReadNumber(el, "endSize", out.endSize, error) || !ReadColor(el, "startColor", out.startColor, error) ||
        !ReadColor(el, "endColor", out.endColor, error) || !ReadNumber(el, "fadeIn", out.fadeIn, error)) {
        return false;
    }
    if (out.lifetime.min <= 0.0f) {
        error = "lifetime must be above 0";
        return false;
    }
    return true;
}

}  // namespace

float ParticleEmitter::SizeAt(float life) const {
    return startSize + (endSize - startSize) * life;
}

Color ParticleEmitter::ColorAt(float life) const {
    auto mix = [life](unsigned char from, unsigned char to) { return from + ((float)to - (float)from) * life; };
    const float shown = life < fadeIn ? life / fadeIn : 1.0f;
    return {(unsigned char)mix(startColor.r, endColor.r), (unsigned char)mix(startColor.g, endColor.g),
            (unsigned char)mix(startColor.b, endColor.b), (unsigned char)(mix(startColor.a, endColor.a) * shown)};
}

Path ParticleEmitter::TexturePath() const {
    return texture.empty() ? Path("Textures/SoftParticle.png", PathRoot::Engine) : Path(texture);
}

bool ParticleEffect::Load(const Path& path, std::string& error) {
    tinyxml2::XMLDocument doc;
    if (!LoadXml(path, doc)) {
        error = std::string("can't read ") + path.c_str();
        return false;
    }
    return Read(doc.RootElement(), error);
}

bool ParticleEffect::Parse(const std::string& xml, std::string& error) {
    tinyxml2::XMLDocument doc;
    if (doc.Parse(xml.c_str()) != tinyxml2::XML_SUCCESS) {
        error = doc.ErrorStr();
        return false;
    }
    return Read(doc.RootElement(), error);
}

bool ParticleEffect::Save(const std::string& path, std::string& error) const {
    tinyxml2::XMLDocument doc;
    Write(doc);
    if (doc.SaveFile(path.c_str()) != tinyxml2::XML_SUCCESS) {
        error = "can't write " + path;
        return false;
    }
    return true;
}

std::string ParticleEffect::ToXml() const {
    tinyxml2::XMLDocument doc;
    Write(doc);
    tinyxml2::XMLPrinter printer;
    doc.Print(&printer);
    return printer.CStr();
}

// Only what differs from a new emitter.
void ParticleEffect::Write(tinyxml2::XMLDocument& doc) const {
    tinyxml2::XMLElement* root = doc.NewElement("ParticleEffect");
    doc.InsertEndChild(root);
    if (duration != 0.0f)
        root->SetAttribute("duration", FloatText(duration).c_str());

    const ParticleEmitter fresh;
    for (const ParticleEmitter& emitter : emitters) {
        tinyxml2::XMLElement* el = root->InsertNewChildElement("Emitter");
        auto number = [&](const char* name, float ParticleEmitter::* field) {
            if (emitter.*field != fresh.*field)
                el->SetAttribute(name, FloatText(emitter.*field).c_str());
        };
        auto range = [&](const char* name, ParticleRange ParticleEmitter::* field) {
            const ParticleRange& value = emitter.*field;
            if (value == fresh.*field)
                return;
            std::string text = FloatText(value.min);
            if (value.max != value.min)
                text += " " + FloatText(value.max);
            el->SetAttribute(name, text.c_str());
        };
        auto color = [&](const char* name, Color ParticleEmitter::* field) {
            if (emitter.*field != fresh.*field)
                el->SetAttribute(name, ColorToHex(emitter.*field).c_str());
        };

        if (!emitter.name.empty())
            el->SetAttribute("name", emitter.name.c_str());
        if (!emitter.texture.empty())
            el->SetAttribute("texture", emitter.texture.c_str());
        if (emitter.blend == BlendMode::Additive)
            el->SetAttribute("blend", "Additive");
        number("rate", &ParticleEmitter::rate);
        if (emitter.burst != fresh.burst)
            el->SetAttribute("burst", emitter.burst);
        number("radius", &ParticleEmitter::radius);
        range("lifetime", &ParticleEmitter::lifetime);
        range("speed", &ParticleEmitter::speed);
        number("spread", &ParticleEmitter::spread);
        number("gravity", &ParticleEmitter::gravity);
        number("drag", &ParticleEmitter::drag);
        number("startSize", &ParticleEmitter::startSize);
        number("endSize", &ParticleEmitter::endSize);
        color("startColor", &ParticleEmitter::startColor);
        color("endColor", &ParticleEmitter::endColor);
        number("fadeIn", &ParticleEmitter::fadeIn);
    }
}

bool ParticleEffect::Read(tinyxml2::XMLElement* root, std::string& error) {
    *this = ParticleEffect{};
    if (!root || std::string(root->Name()) != "ParticleEffect") {
        error = "the root element must be <ParticleEffect>";
        return false;
    }
    if (!ReadNumber(root, "duration", duration, error))
        return false;

    for (auto* el = root->FirstChildElement("Emitter"); el; el = el->NextSiblingElement("Emitter")) {
        ParticleEmitter emitter;
        if (!ReadEmitter(el, emitter, error))
            return false;
        emitters.push_back(std::move(emitter));
    }
    return true;
}

void ParticleState::Update(const ParticleEffect& effect, Vector3 origin, bool playing, float deltaTime) {
    const bool starting = playing && !playing_;
    if (starting)
        time_ = 0.0f;
    playing_ = playing;

    float spawning = playing ? deltaTime : 0.0f;  // how much of this frame it spawns for
    if (effect.duration > 0.0f)
        spawning = std::clamp(effect.duration - time_, 0.0f, spawning);
    const float since = deltaTime - spawning;
    time_ += deltaTime;

    emitters.resize(effect.emitters.size());  // a reloaded effect can have more or fewer
    for (size_t i = 0; i < emitters.size(); ++i) {
        const ParticleEmitter& emitter = effect.emitters[i];
        Emitter& state = emitters[i];

        for (Particle& p : state.particles)
            Advance(emitter, p, deltaTime);
        std::erase_if(state.particles, [](const Particle& p) { return p.age >= p.lifetime; });

        if (starting) {
            state.owed = 0.0f;
            for (int n = 0; n < emitter.burst; ++n)
                Spawn(emitter, state, origin, deltaTime);
        }
        // Spread across the frame, so a slow one doesn't spawn in clumps.
        state.owed += emitter.rate * spawning;
        while (state.owed >= 1.0f) {
            state.owed -= 1.0f;
            Spawn(emitter, state, origin, since + state.owed / emitter.rate);
        }
    }
}

size_t ParticleState::Count() const {
    size_t count = 0;
    for (const Emitter& emitter : emitters)
        count += emitter.particles.size();
    return count;
}

void ParticleState::Spawn(const ParticleEmitter& emitter, Emitter& state, Vector3 origin, float age) {
    if (state.particles.size() >= kMaxParticlesPerEmitter)
        return;

    // A direction within `degrees` of straight up, evenly over that part of the sphere.
    auto direction = [this](float degrees) -> Vector3 {
        const float up = Random(std::cos(std::clamp(degrees, 0.0f, 180.0f) * DegToRad), 1.0f);
        const float around = Random(0.0f, 360.0f) * DegToRad;
        const float out = std::sqrt(std::max(0.0f, 1.0f - up * up));
        return {out * std::cos(around), up, out * std::sin(around)};
    };

    Particle p;
    const Vector3 offset = direction(180.0f);
    const float distance = emitter.radius * std::cbrt(Random(0.0f, 1.0f));
    p.position = {origin.x + offset.x * distance, origin.y + offset.y * distance, origin.z + offset.z * distance};
    const Vector3 heading = direction(emitter.spread);
    const float speed = Random(emitter.speed.min, emitter.speed.max);
    p.velocity = {heading.x * speed, heading.y * speed, heading.z * speed};
    p.lifetime = Random(emitter.lifetime.min, emitter.lifetime.max);

    Advance(emitter, p, age);
    if (p.age < p.lifetime)
        state.particles.push_back(p);
}

float ParticleState::Random(float min, float max) {
    return min + (max - min) * std::generate_canonical<float, 24>(random_);
}

}  // namespace Elysium
