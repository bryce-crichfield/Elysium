#pragma once

#include <random>
#include <string>
#include <vector>

#include "Core/Graphics.h"
#include "Core/Math/MathTypes.h"
#include "Core/Path.h"

namespace tinyxml2 {
class XMLDocument;
class XMLElement;
}

namespace Elysium {

// Each particle picks its own value in between.
struct ParticleRange {
    float min = 0.0f, max = 0.0f;
    bool operator==(const ParticleRange&) const = default;
};

// One kind of particle in an effect. Distances are world units, times seconds.
struct ParticleEmitter {
    std::string name;
    std::string texture;  // empty is the engine's soft dot
    BlendMode blend = BlendMode::Alpha;

    float rate = 0.0f;    // particles a second
    int burst = 0;        // particles at once, each time the effect starts
    float radius = 0.0f;  // of the sphere they start in

    ParticleRange lifetime{1.0f, 1.0f};
    ParticleRange speed;
    float spread = 0.0f;   // degrees off straight up; 180 is every direction
    float gravity = 0.0f;  // negative rises
    float drag = 0.0f;     // share of the speed lost a second

    // Over a particle's life.
    float startSize = 8.0f, endSize = 8.0f;
    Color startColor = Colors::White, endColor = Colors::White;
    float fadeIn = 0.0f;  // share of the life spent fading in

    // `life` runs from 0 at birth to 1 at death.
    float SizeAt(float life) const;
    Color ColorAt(float life) const;
    Path TexturePath() const;

    bool operator==(const ParticleEmitter&) const = default;
};

// A particle effect file: every emitter plays at once.
//
//```
// <ParticleEffect duration="0">
//     <Emitter name="Embers" texture="Textures/Spark.png" blend="Additive" rate="6" lifetime="0.8 1.6" .../>
// </ParticleEffect>
//```
//
// A lifetime or speed is one number, or "min max".
struct ParticleEffect {
    float duration = 0.0f;  // how long it spawns for once started; 0 is until it's switched off
    std::vector<ParticleEmitter> emitters;

    bool Load(const Path& path, std::string& error);
    bool Parse(const std::string& xml, std::string& error);
    bool Save(const std::string& path, std::string& error) const;  // drops comments
    std::string ToXml() const;

    bool operator==(const ParticleEffect&) const = default;

   private:
    bool Read(tinyxml2::XMLElement* root, std::string& error);
    void Write(tinyxml2::XMLDocument& doc) const;
};

// In GL space (Core/Math/World3D.h), where y is up and every axis has one scale.
struct Particle {
    Vector3 position, velocity;
    float age = 0.0f, lifetime = 1.0f;
};

// One playing copy of an effect.
struct ParticleState {
    struct Emitter {
        std::vector<Particle> particles;
        float owed = 0.0f;  // the fraction of a particle the rate has built up
    };
    std::vector<Emitter> emitters;  // the effect's, in order

    ParticleState() = default;
    explicit ParticleState(unsigned int seed) : random_(seed) {}

    // Moves what's alive, then, while `playing`, spawns at `origin`. Going from not playing to
    // playing starts the effect over, leaving its live particles be.
    void Update(const ParticleEffect& effect, Vector3 origin, bool playing, float deltaTime);
    size_t Count() const;

   private:
    void Spawn(const ParticleEmitter& emitter, Emitter& state, Vector3 origin, float age);
    float Random(float min, float max);

    std::minstd_rand random_;
    bool playing_ = false;
    float time_ = 0.0f;  // since it started
};

}  // namespace Elysium
