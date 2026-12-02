#pragma once

#include "core/Types.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace visuality {

enum class Kind : std::uint8_t {
    Sparkle = 0,
    Soul,
    Charge,
    WaterCircle,
    SlimeSmall,
    SlimeMedium,
    SlimeBig,
    Bone,
    WitherBone,
    Emerald,
    Feather,
    ColdFeather,
    WarmFeather,
    Count
};

enum class BlockKind : std::uint8_t {
    None = 0,
    AmethystCluster,
    SoulBlock,
    ShinyBlock,
    Water
};

struct Config {
    int                      version             = 1;
    bool                     enabled             = true;
    bool                     debug               = false;
    int                      maxParticles        = 800;
    float                    density             = 1.0f;
    int                      blockRadius         = 16;
    bool                     sparkleEnabled      = true;
    bool                     shinyBlocksEnabled  = true;
    bool                     shinyArmorEnabled   = true;
    bool                     hitParticlesEnabled = true;
    bool                     slimeEnabled        = true;
    std::string              slimeColor          = "#88FF79";
    bool                     chargeEnabled       = true;
    bool                     soulEnabled         = true;
    bool                     waterCirclesEnabled = true;
    bool                     waterCirclesColored = true;
    int                      waterCirclesDensity = 10;
    int                      waterCirclesRadius  = 16;
    std::vector<std::string> hitParticleEntries  = {
        "minecraft:skeleton/visuality:bone",
        "minecraft:skeleton_horse/visuality:bone",
        "minecraft:stray/visuality:bone",
        "minecraft:wither_skeleton/visuality:wither_bone",
        "minecraft:chicken/visuality:feather",
        "minecraft:villager/visuality:emerald",
        "minecraft:villager_v2/visuality:emerald",
    };
    std::vector<std::string> shinyArmorEntries = {
        "minecraft:golden_helmet",
        "minecraft:golden_chestplate",
        "minecraft:golden_leggings",
        "minecraft:golden_boots",
        "minecraft:diamond_helmet",
        "minecraft:diamond_chestplate",
        "minecraft:diamond_leggings",
        "minecraft:diamond_boots",
    };
    std::vector<std::string> shinyBlockEntries = {
        "#minecraft:gold_ores",
        "#minecraft:diamond_ores",
        "#minecraft:emerald_ores",
    };
};

void clampConfig(Config& cfg);

std::optional<Kind> parseParticleKind(std::string_view name);

class ConfigRules {
public:
    void rebuild(Config const& cfg);

    std::uint32_t       slimeRgb() const { return slimeRgb_; }
    bool                isShinyArmor(std::string_view itemName) const;
    bool                isShinyBlock(std::string_view blockName) const;
    BlockKind           classifyBlock(std::string_view blockName) const;
    std::optional<Kind> hitParticleFor(std::string_view actorName) const;

private:
    std::uint32_t                               slimeRgb_ = 0x88FF79u;
    std::unordered_set<std::string>             shinyArmor_;
    std::unordered_set<std::string>             shinyBlocks_;
    std::unordered_map<std::string, Kind>       hitParticles_;
};

} // namespace visuality
