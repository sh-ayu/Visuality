#include "core/Config.h"

#include <algorithm>
#include <array>

namespace visuality {

namespace {

void expandBlockTag(std::string_view tag, std::unordered_set<std::string>& out) {
    struct TagEntry {
        std::string_view tag;
        std::string_view block;
    };
    static constexpr std::array<TagEntry, 21> kTags{{
        {"#minecraft:gold_ores", "minecraft:gold_ore"},
        {"#minecraft:gold_ores", "minecraft:deepslate_gold_ore"},
        {"#minecraft:gold_ores", "minecraft:nether_gold_ore"},
        {"#minecraft:diamond_ores", "minecraft:diamond_ore"},
        {"#minecraft:diamond_ores", "minecraft:deepslate_diamond_ore"},
        {"#minecraft:emerald_ores", "minecraft:emerald_ore"},
        {"#minecraft:emerald_ores", "minecraft:deepslate_emerald_ore"},
        {"#minecraft:iron_ores", "minecraft:iron_ore"},
        {"#minecraft:iron_ores", "minecraft:deepslate_iron_ore"},
        {"#minecraft:copper_ores", "minecraft:copper_ore"},
        {"#minecraft:copper_ores", "minecraft:deepslate_copper_ore"},
        {"#minecraft:redstone_ores", "minecraft:redstone_ore"},
        {"#minecraft:redstone_ores", "minecraft:deepslate_redstone_ore"},
        {"#minecraft:redstone_ores", "minecraft:lit_redstone_ore"},
        {"#minecraft:redstone_ores", "minecraft:lit_deepslate_redstone_ore"},
        {"#minecraft:lapis_ores", "minecraft:lapis_ore"},
        {"#minecraft:lapis_ores", "minecraft:deepslate_lapis_ore"},
        {"#minecraft:coal_ores", "minecraft:coal_ore"},
        {"#minecraft:coal_ores", "minecraft:deepslate_coal_ore"},
        {"#minecraft:quartz_ores", "minecraft:quartz_ore"},
        {"#minecraft:amethyst_clusters", "minecraft:amethyst_cluster"},
    }};
    for (auto const& e : kTags) {
        if (e.tag == tag) out.emplace(e.block);
    }
}

} // namespace

void clampConfig(Config& cfg) {
    cfg.maxParticles        = std::clamp(cfg.maxParticles, 50, 4000);
    cfg.density             = std::clamp(cfg.density, 0.0f, 4.0f);
    cfg.blockRadius         = std::clamp(cfg.blockRadius, 4, 32);
    cfg.waterCirclesDensity = std::clamp(cfg.waterCirclesDensity, 0, 30);
    cfg.waterCirclesRadius  = std::clamp(cfg.waterCirclesRadius, 4, 32);
}

std::optional<Kind> parseParticleKind(std::string_view name) {
    std::string norm = normalizeIdentifier(name);
    if (norm == "visuality:sparkle" || norm == "minecraft:sparkle") return Kind::Sparkle;
    if (norm == "visuality:soul" || norm == "minecraft:soul") return Kind::Soul;
    if (norm == "visuality:charge" || norm == "minecraft:charge") return Kind::Charge;
    if (norm == "visuality:water_circle" || norm == "minecraft:water_circle") return Kind::WaterCircle;
    if (norm == "visuality:small_slime_blob") return Kind::SlimeSmall;
    if (norm == "visuality:medium_slime_blob") return Kind::SlimeMedium;
    if (norm == "visuality:big_slime_blob") return Kind::SlimeBig;
    if (norm == "visuality:bone" || norm == "minecraft:bone") return Kind::Bone;
    if (norm == "visuality:wither_bone" || norm == "minecraft:wither_bone") return Kind::WitherBone;
    if (norm == "visuality:emerald" || norm == "minecraft:emerald") return Kind::Emerald;
    if (norm == "visuality:feather" || norm == "minecraft:feather") return Kind::Feather;
    if (norm == "visuality:cold_feather" || norm == "minecraft:cold_feather") return Kind::ColdFeather;
    if (norm == "visuality:warm_feather" || norm == "minecraft:warm_feather") return Kind::WarmFeather;
    return std::nullopt;
}

void ConfigRules::rebuild(Config const& cfg) {
    slimeRgb_ = parseHexColor(cfg.slimeColor, 0x88FF79u);

    shinyArmor_.clear();
    for (auto const& raw : cfg.shinyArmorEntries) {
        auto id = normalizeIdentifier(raw);
        if (!id.empty() && id.front() != '#') shinyArmor_.insert(std::move(id));
    }

    shinyBlocks_.clear();
    for (auto const& raw : cfg.shinyBlockEntries) {
        auto id = normalizeIdentifier(raw);
        if (id.empty()) continue;
        if (id.front() == '#') expandBlockTag(id, shinyBlocks_);
        else shinyBlocks_.insert(std::move(id));
    }

    hitParticles_.clear();
    for (auto const& raw : cfg.hitParticleEntries) {
        auto const slash = raw.find('/');
        if (slash == std::string::npos) continue;
        auto const actorId = normalizeIdentifier(std::string_view(raw).substr(0, slash));
        auto const kind    = parseParticleKind(std::string_view(raw).substr(slash + 1));
        if (actorId.empty() || !kind) continue;
        hitParticles_[actorId] = *kind;
        if (actorId == "minecraft:villager") {
            hitParticles_.try_emplace("minecraft:villager_v2", *kind);
        }
    }
}

bool ConfigRules::isShinyArmor(std::string_view itemName) const {
    if (itemName.empty()) return false;
    return shinyArmor_.contains(normalizeIdentifier(itemName));
}

bool ConfigRules::isShinyBlock(std::string_view blockName) const {
    if (blockName.empty()) return false;
    return shinyBlocks_.contains(normalizeIdentifier(blockName));
}

BlockKind ConfigRules::classifyBlock(std::string_view blockName) const {
    if (blockName.empty()) return BlockKind::None;
    auto const norm = normalizeIdentifier(blockName);
    if (norm == "minecraft:amethyst_cluster") return BlockKind::AmethystCluster;
    if (norm == "minecraft:soul_sand" || norm == "minecraft:soul_soil") return BlockKind::SoulBlock;
    if (norm == "minecraft:water" || norm == "minecraft:flowing_water") return BlockKind::Water;
    if (shinyBlocks_.contains(norm)) return BlockKind::ShinyBlock;
    return BlockKind::None;
}

std::optional<Kind> ConfigRules::hitParticleFor(std::string_view actorName) const {
    if (actorName.empty()) return std::nullopt;
    auto it = hitParticles_.find(normalizeIdentifier(actorName));
    if (it == hitParticles_.end()) return std::nullopt;
    return it->second;
}

} // namespace visuality
