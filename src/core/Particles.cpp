#include "core/Particles.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace visuality {

namespace {

constexpr float kTau = 6.28318530718f;

float baseQuadSize(Rng& rng) {
    // Matches vanilla SingleQuadParticle: 0.1f * (random * 0.5f + 0.5f) * 2.0f -> [0.1, 0.2]
    return 0.1f * (rng.nextFloat() * 0.5f + 0.5f) * 2.0f;
}

std::size_t frameIndex(float age, float lifetime, std::size_t count) {
    if (count <= 1 || lifetime <= 1e-5f) return 0;
    float const t = std::clamp(age / lifetime, 0.0f, 0.9999f);
    return static_cast<std::size_t>(t * static_cast<float>(count));
}

bool isSolidFalling(Kind k) {
    return k == Kind::Bone || k == Kind::WitherBone || k == Kind::Emerald;
}

bool isFeather(Kind k) {
    return k == Kind::Feather || k == Kind::ColdFeather || k == Kind::WarmFeather;
}

bool isSlime(Kind k) {
    return k == Kind::SlimeSmall || k == Kind::SlimeMedium || k == Kind::SlimeBig;
}

} // namespace

Particle makeSparkle(Vec pos, Rng& rng) {
    Particle p;
    p.kind     = Kind::Sparkle;
    p.pos      = pos;
    p.lifetime = static_cast<float>(5 + rng.nextInt(4)) * 0.05f;
    p.size     = baseQuadSize(rng) * 1.1f;
    p.rgb      = 0xFFFFFFu;
    p.unlit    = true;
    return p;
}

Particle makeSoul(Vec pos, Rng& rng) {
    Particle p;
    p.kind     = Kind::Soul;
    p.pos      = pos;
    p.vel      = {(rng.nextFloat() * 2.0f - 1.0f) * 0.1f * 20.0f,
                  (0.1f + rng.nextFloat() * 0.1f) * 20.0f,
                  (rng.nextFloat() * 2.0f - 1.0f) * 0.1f * 20.0f};
    p.lifetime = static_cast<float>(16 + rng.nextInt(5)) * 0.05f;
    p.size     = baseQuadSize(rng) * (1.8f + rng.nextFloat() * 0.8f);
    p.rgb      = 0xFFFFFFu;
    p.unlit    = true;
    return p;
}

Particle makeCharge(Vec pos, Rng& rng) {
    Particle p;
    p.kind     = Kind::Charge;
    p.pos      = pos;
    p.lifetime = static_cast<float>(8 + rng.nextInt(4)) * 0.05f;
    p.size     = baseQuadSize(rng) * 1.25f;
    p.rgb      = 0xFFFFFFu;
    p.unlit    = true;
    return p;
}

Particle makeWaterCircle(Vec pos, std::uint32_t rgb, Rng& rng) {
    Particle p;
    p.kind       = Kind::WaterCircle;
    p.pos        = pos;
    p.lifetime   = static_cast<float>(5 + rng.nextInt(3)) * 0.05f;
    p.size       = baseQuadSize(rng) * (2.0f + static_cast<float>(rng.nextInt(11)) * 0.1f);
    p.rgb        = rgb;
    p.horizontal = true;
    return p;
}

Particle makeSlimeBlob(Vec pos, int sizeTier, std::uint32_t rgb, float groundY, Rng& rng) {
    Particle p;
    float    scaleBase = 1.0f;
    if (sizeTier <= 1) {
        p.kind    = Kind::SlimeSmall;
        scaleBase = 1.0f;
    } else if (sizeTier == 2) {
        p.kind    = Kind::SlimeMedium;
        scaleBase = 1.0f;
    } else {
        p.kind    = Kind::SlimeBig;
        scaleBase = 2.0f;
    }
    p.pos       = pos;
    p.vel       = {rng.range(-0.9f, 0.9f), rng.range(0.4f, 1.4f), rng.range(-0.9f, 0.9f)};
    p.lifetime  = static_cast<float>(10 + rng.nextInt(7)) * 0.05f;
    p.size      = baseQuadSize(rng) * (scaleBase + static_cast<float>(rng.nextInt(6)) * 0.1f);
    p.groundY   = groundY;
    p.rgb       = rgb;
    p.baseAlpha = 0.8f;
    p.variant   = static_cast<std::uint8_t>(rng.nextInt(4));
    return p;
}

Particle makeHitParticle(Kind kind, Vec pos, float groundY, Rng& rng) {
    Particle p;
    p.kind     = kind;
    p.pos      = pos;
    p.vel      = {(rng.nextFloat() * 2.0f - 1.0f) * 4.0f,
                  (0.30f + static_cast<float>(rng.nextInt(11)) * 0.01f) * 20.0f,
                  (rng.nextFloat() * 2.0f - 1.0f) * 4.0f};
    float const lifeTicks = std::floor(8.0f / (rng.nextFloat() * 0.8f + 0.2f)) + 12.0f;
    p.lifetime            = lifeTicks * 0.05f;
    if (isFeather(kind)) {
        p.size = baseQuadSize(rng) * (0.7f + static_cast<float>(rng.nextInt(6)) * 0.1f);
    } else {
        p.size = baseQuadSize(rng) * (1.1f + static_cast<float>(rng.nextInt(6)) * 0.1f);
    }
    p.roll    = rng.nextFloat() * kTau;
    p.groundY = groundY;
    p.rgb     = 0xFFFFFFu;
    return p;
}

SpriteId spriteOf(Particle const& p) {
    switch (p.kind) {
    case Kind::Sparkle: {
        static constexpr std::array<SpriteId, 6> kFrames{
            SpriteId::Sparkle0, SpriteId::Sparkle1, SpriteId::Sparkle2,
            SpriteId::Sparkle3, SpriteId::Sparkle4, SpriteId::Sparkle5,
        };
        return kFrames[frameIndex(p.age, p.lifetime, kFrames.size())];
    }
    case Kind::Soul: {
        static constexpr std::array<SpriteId, 11> kFrames{
            SpriteId::Soul0, SpriteId::Soul1, SpriteId::Soul2, SpriteId::Soul3, SpriteId::Soul4,
            SpriteId::Soul5, SpriteId::Soul6, SpriteId::Soul7, SpriteId::Soul8, SpriteId::Soul9,
            SpriteId::Soul10,
        };
        return kFrames[frameIndex(p.age, p.lifetime, kFrames.size())];
    }
    case Kind::Charge: {
        static constexpr std::array<SpriteId, 7> kFrames{
            SpriteId::Charge0, SpriteId::Empty, SpriteId::Charge1, SpriteId::Empty,
            SpriteId::Charge2, SpriteId::Empty, SpriteId::Charge3,
        };
        return kFrames[frameIndex(p.age, p.lifetime, kFrames.size())];
    }
    case Kind::WaterCircle: {
        static constexpr std::array<SpriteId, 5> kFrames{
            SpriteId::WaterCircle0, SpriteId::WaterCircle1, SpriteId::WaterCircle2,
            SpriteId::WaterCircle3, SpriteId::WaterCircle4,
        };
        return kFrames[frameIndex(p.age, p.lifetime, kFrames.size())];
    }
    case Kind::SlimeSmall:
        return static_cast<SpriteId>(static_cast<std::uint8_t>(SpriteId::SmallSlime0) + (p.variant & 3u));
    case Kind::SlimeMedium:
        return static_cast<SpriteId>(static_cast<std::uint8_t>(SpriteId::MediumSlime0) + (p.variant & 3u));
    case Kind::SlimeBig:
        return static_cast<SpriteId>(static_cast<std::uint8_t>(SpriteId::BigSlime0) + (p.variant & 3u));
    case Kind::Bone:
        return SpriteId::Bone;
    case Kind::WitherBone:
        return SpriteId::WitherBone;
    case Kind::Emerald:
        return SpriteId::Emerald;
    case Kind::Feather:
        return SpriteId::Feather;
    case Kind::ColdFeather:
        return SpriteId::ColdFeather;
    case Kind::WarmFeather:
        return SpriteId::WarmFeather;
    default:
        return SpriteId::Empty;
    }
}

float alphaOf(Particle const& p) {
    if (p.lifetime <= 1e-5f || p.age >= p.lifetime) return 0.0f;
    if (p.kind == Kind::Sparkle || p.kind == Kind::Charge || p.kind == Kind::Soul) {
        return p.baseAlpha;
    }
    float const half = p.lifetime * 0.5f;
    if (p.age <= half) return p.baseAlpha;
    // Matches Visuality: 1.0 - (age - lifetime/2) / lifetime, scaled by baseAlpha
    float const fade = 1.0f - (p.age - half) / p.lifetime;
    return std::clamp(fade * p.baseAlpha, 0.0f, 1.0f);
}

ParticleSystem::ParticleSystem(std::size_t capacity) : capacity_(std::max<std::size_t>(1, capacity)) {
    particles_.reserve(capacity_);
}

void ParticleSystem::setCapacity(std::size_t capacity) {
    capacity_ = std::max<std::size_t>(1, capacity);
    while (particles_.size() > capacity_) {
        auto const k = static_cast<std::size_t>(particles_.back().kind);
        if (counts_[k] > 0) --counts_[k];
        particles_.pop_back();
    }
}

bool ParticleSystem::add(Particle const& p) {
    if (particles_.size() >= capacity_) return false;
    particles_.push_back(p);
    ++counts_[static_cast<std::size_t>(p.kind)];
    return true;
}

void ParticleSystem::clear() {
    particles_.clear();
    counts_.fill(0);
}

void ParticleSystem::update(float dt) {
    dt = std::clamp(dt, 0.0f, 0.1f);
    if (dt <= 0.0f) return;

    float const ticks = dt * 20.0f;
    float const drag  = std::pow(0.96f, ticks);

    std::size_t write = 0;
    for (std::size_t i = 0; i < particles_.size(); ++i) {
        Particle& p = particles_[i];
        p.age += dt;
        if (p.age >= p.lifetime) {
            auto const k = static_cast<std::size_t>(p.kind);
            if (counts_[k] > 0) --counts_[k];
            continue;
        }

        if (p.kind == Kind::Soul) {
            p.pos += p.vel * dt;
            p.vel = p.vel * std::pow(0.98f, ticks);
        } else if (isSlime(p.kind)) {
            if (!p.landed) {
                p.vel.y -= 16.0f * dt; // gravity = 1.0 (~0.04/tick^2 * 400)
                p.pos += p.vel * dt;
                p.vel.x *= drag;
                p.vel.z *= drag;
                if (p.groundY > kNoGround * 0.5f && p.pos.y <= p.groundY + 0.08f) {
                    p.pos.y  = p.groundY + 0.08f;
                    p.vel    = {};
                    p.landed = true;
                }
            }
        } else if (isSolidFalling(p.kind)) {
            if (!p.landed) {
                float const ageTicks = p.age * 20.0f;
                if (ageTicks <= 10.0f) {
                    p.vel.y -= (20.0f + ageTicks * 2.0f) * dt;
                } else {
                    p.vel.y -= 18.0f * dt;
                }
                p.pos += p.vel * dt;
                p.vel.x *= drag;
                p.vel.z *= drag;
                if (p.groundY > kNoGround * 0.5f && p.pos.y <= p.groundY + 0.08f) {
                    p.pos.y  = p.groundY + 0.08f;
                    p.vel    = {};
                    p.landed = true;
                }
            }
        } else if (isFeather(p.kind)) {
            if (!p.landed) {
                float const ageTicks = p.age * 20.0f;
                if (ageTicks <= 10.0f) {
                    p.vel.y -= 20.0f * dt;
                } else {
                    // Gentle terminal drift like Visuality's FeatherParticle
                    p.vel.y = std::max(p.vel.y - 4.0f * dt, -1.6f);
                }
                p.pos += p.vel * dt;
                p.vel.x *= drag;
                p.vel.z *= drag;
                if (p.groundY > kNoGround * 0.5f && p.pos.y <= p.groundY + 0.08f) {
                    p.pos.y  = p.groundY + 0.08f;
                    p.vel    = {};
                    p.landed = true;
                }
            }
        }

        if (write != i) particles_[write] = p;
        ++write;
    }
    particles_.resize(write);
}

} // namespace visuality
