#pragma once

#include <cstdint>
#include <vector>

namespace visuality {

inline constexpr int kAtlasWidth  = 256;
inline constexpr int kAtlasHeight = 128;

enum class SpriteId : std::uint8_t {
    Empty = 0,
    Sparkle0,
    Sparkle1,
    Sparkle2,
    Sparkle3,
    Sparkle4,
    Sparkle5,
    Soul0,
    Soul1,
    Soul2,
    Soul3,
    Soul4,
    Soul5,
    Soul6,
    Soul7,
    Soul8,
    Soul9,
    Soul10,
    Charge0,
    Charge1,
    Charge2,
    Charge3,
    WaterCircle0,
    WaterCircle1,
    WaterCircle2,
    WaterCircle3,
    WaterCircle4,
    SmallSlime0,
    SmallSlime1,
    SmallSlime2,
    SmallSlime3,
    MediumSlime0,
    MediumSlime1,
    MediumSlime2,
    MediumSlime3,
    BigSlime0,
    BigSlime1,
    BigSlime2,
    BigSlime3,
    Bone,
    WitherBone,
    Emerald,
    Feather,
    ColdFeather,
    WarmFeather,
    Count
};

struct UvRect {
    float u0 = 0.0f;
    float v0 = 0.0f;
    float u1 = 1.0f;
    float v1 = 1.0f;
};

UvRect                    uvOf(SpriteId id);
std::vector<std::uint8_t> buildAtlasRgba();

} // namespace visuality
