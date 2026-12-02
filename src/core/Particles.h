#pragma once

#include "core/Atlas.h"
#include "core/Config.h"
#include "core/Types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace visuality {

inline constexpr float kNoGround = -1e9f;

struct Particle {
    Kind          kind       = Kind::Sparkle;
    Vec           pos        = {};
    Vec           vel        = {};
    float         age        = 0.0f;
    float         lifetime   = 0.35f;
    float         size       = 0.15f;
    float         roll       = 0.0f;
    float         groundY    = kNoGround;
    std::uint32_t rgb        = 0xFFFFFFu;
    float         baseAlpha  = 1.0f;
    std::uint8_t  variant    = 0;
    bool          landed     = false;
    bool          horizontal = false;
    bool          unlit      = false;
};

Particle makeSparkle(Vec pos, Rng& rng);
Particle makeSoul(Vec pos, Rng& rng);
Particle makeCharge(Vec pos, Rng& rng);
Particle makeWaterCircle(Vec pos, std::uint32_t rgb, Rng& rng);
Particle makeSlimeBlob(Vec pos, int sizeTier, std::uint32_t rgb, float groundY, Rng& rng);
Particle makeHitParticle(Kind kind, Vec pos, float groundY, Rng& rng);

SpriteId spriteOf(Particle const& p);
float    alphaOf(Particle const& p);

class ParticleSystem {
public:
    explicit ParticleSystem(std::size_t capacity = 800);

    void        setCapacity(std::size_t capacity);
    std::size_t capacity() const { return capacity_; }
    bool        add(Particle const& p);
    void        update(float dt);
    void        clear();

    std::size_t                 size() const { return particles_.size(); }
    std::size_t                 count(Kind k) const { return counts_[static_cast<std::size_t>(k)]; }
    std::vector<Particle> const& particles() const { return particles_; }

private:
    std::size_t                                               capacity_;
    std::vector<Particle>                                     particles_;
    std::array<std::size_t, static_cast<std::size_t>(Kind::Count)> counts_{};
};

} // namespace visuality
