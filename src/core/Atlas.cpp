#include "core/Atlas.h"
#include "core/AtlasData.h"

#include <cstddef>

namespace visuality {

static_assert(static_cast<int>(SpriteId::Count) == atlas_data::kSpriteCount, "SpriteId enum must match AtlasData");

UvRect uvOf(SpriteId id) {
    auto const idx = static_cast<std::size_t>(id);
    if (idx >= atlas_data::kSprites.size()) return {};
    auto const& s = atlas_data::kSprites[idx];
    return {s.u0, s.v0, s.u1, s.v1};
}

std::vector<std::uint8_t> buildAtlasRgba() {
    std::vector<std::uint8_t> out(static_cast<std::size_t>(kAtlasWidth) * static_cast<std::size_t>(kAtlasHeight) * 4u, 0u);
    for (auto const& s : atlas_data::kSprites) {
        auto const rowBytes = static_cast<std::size_t>(s.w) * 4u;
        for (int y = 0; y < s.h; ++y) {
            auto const srcOff = static_cast<std::size_t>(s.offset) + static_cast<std::size_t>(y) * rowBytes;
            auto const dstOff = (static_cast<std::size_t>(s.y + y) * static_cast<std::size_t>(kAtlasWidth)
                                 + static_cast<std::size_t>(s.x))
                              * 4u;
            for (std::size_t i = 0; i < rowBytes; ++i) {
                out[dstOff + i] = atlas_data::kSpritePixels[srcOff + i];
            }
        }
    }
    return out;
}

} // namespace visuality
