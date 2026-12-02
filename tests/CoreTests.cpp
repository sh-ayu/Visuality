#include "core/Atlas.h"
#include "core/Config.h"
#include "core/Particles.h"
#include "core/Types.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

using namespace visuality;

namespace {

int gPassed = 0;
int gFailed = 0;

void check(bool cond, char const* expr, int line) {
    if (cond) {
        ++gPassed;
    } else {
        ++gFailed;
        std::cerr << "FAIL line " << line << ": " << expr << "\n";
    }
}

#define CHECK(expr) check((expr), #expr, __LINE__)

void testTypesAndParsing() {
    CHECK(normalizeIdentifier("gold_ore") == "minecraft:gold_ore");
    CHECK(normalizeIdentifier("  #Minecraft:Gold_Ores ") == "#minecraft:gold_ores");
    CHECK(normalizeIdentifier("visuality:Sparkle") == "visuality:sparkle");
    CHECK(parseHexColor("#88FF79", 0) == 0x88FF79u);
    CHECK(parseHexColor("88ff79", 0) == 0x88FF79u);
    CHECK(parseHexColor("bad", 0x123456u) == 0x123456u);

    CHECK(blockKey(10, 64, -20) != blockKey(10, 64, -21));
    CHECK(blockKey(-1, -64, -1) == blockKey(-1, -64, -1));

    Cooldowns cd;
    CHECK(cd.ready(1, 100, 10));
    CHECK(!cd.ready(1, 105, 10));
    CHECK(cd.ready(1, 110, 10));
    cd.prune(500, 100);
    CHECK(cd.ready(1, 501, 1000));
}

void testConfigRules() {
    Config cfg;
    cfg.maxParticles        = 99999;
    cfg.density             = -5.0f;
    cfg.blockRadius         = 1;
    cfg.waterCirclesDensity = 100;
    cfg.waterCirclesRadius  = 2;
    clampConfig(cfg);
    CHECK(cfg.maxParticles == 4000);
    CHECK(cfg.density == 0.0f);
    CHECK(cfg.blockRadius == 4);
    CHECK(cfg.waterCirclesDensity == 30);
    CHECK(cfg.waterCirclesRadius == 4);

    Config defaults;
    ConfigRules rules;
    rules.rebuild(defaults);
    CHECK(rules.slimeRgb() == 0x88FF79u);
    CHECK(rules.isShinyArmor("minecraft:golden_helmet"));
    CHECK(rules.isShinyArmor("diamond_boots"));
    CHECK(!rules.isShinyArmor("minecraft:iron_helmet"));

    CHECK(rules.classifyBlock("minecraft:amethyst_cluster") == BlockKind::AmethystCluster);
    CHECK(rules.classifyBlock("minecraft:soul_sand") == BlockKind::SoulBlock);
    CHECK(rules.classifyBlock("minecraft:soul_soil") == BlockKind::SoulBlock);
    CHECK(rules.classifyBlock("minecraft:water") == BlockKind::Water);
    CHECK(rules.classifyBlock("minecraft:gold_ore") == BlockKind::ShinyBlock);
    CHECK(rules.classifyBlock("minecraft:deepslate_diamond_ore") == BlockKind::ShinyBlock);
    CHECK(rules.classifyBlock("minecraft:nether_gold_ore") == BlockKind::ShinyBlock);
    CHECK(rules.classifyBlock("minecraft:emerald_ore") == BlockKind::ShinyBlock);
    CHECK(rules.classifyBlock("minecraft:stone") == BlockKind::None);

    CHECK(rules.hitParticleFor("minecraft:skeleton") == Kind::Bone);
    CHECK(rules.hitParticleFor("minecraft:stray") == Kind::Bone);
    CHECK(rules.hitParticleFor("minecraft:skeleton_horse") == Kind::Bone);
    CHECK(rules.hitParticleFor("minecraft:wither_skeleton") == Kind::WitherBone);
    CHECK(rules.hitParticleFor("minecraft:chicken") == Kind::Feather);
    CHECK(rules.hitParticleFor("minecraft:villager") == Kind::Emerald);
    CHECK(rules.hitParticleFor("minecraft:villager_v2") == Kind::Emerald);
    CHECK(!rules.hitParticleFor("minecraft:cow").has_value());

    // Custom villager-only config should still alias villager_v2 on Bedrock.
    Config custom;
    custom.hitParticleEntries = {"minecraft:villager/visuality:emerald", "minecraft:creeper/visuality:charge"};
    rules.rebuild(custom);
    CHECK(rules.hitParticleFor("minecraft:villager_v2") == Kind::Emerald);
    CHECK(rules.hitParticleFor("minecraft:creeper") == Kind::Charge);
}

void testAtlasIntegrity() {
    auto rgba = buildAtlasRgba();
    CHECK(rgba.size() == static_cast<std::size_t>(kAtlasWidth) * static_cast<std::size_t>(kAtlasHeight) * 4u);

    bool anyNonZero = false;
    for (auto b : rgba) {
        if (b != 0) {
            anyNonZero = true;
            break;
        }
    }
    CHECK(anyNonZero);

    for (int i = 0; i < static_cast<int>(SpriteId::Count); ++i) {
        auto uv = uvOf(static_cast<SpriteId>(i));
        CHECK(uv.u0 >= 0.0f && uv.u0 < uv.u1 && uv.u1 <= 1.0f);
        CHECK(uv.v0 >= 0.0f && uv.v0 < uv.v1 && uv.v1 <= 1.0f);
    }
}

void testParticlesAndAnimations() {
    Rng rng(42);

    // Sparkle animation progression (6 frames)
    Particle sp = makeSparkle({0, 1, 0}, rng);
    CHECK(spriteOf(sp) == SpriteId::Sparkle0);
    sp.age = sp.lifetime * 0.9f;
    CHECK(spriteOf(sp) == SpriteId::Sparkle5);
    CHECK(alphaOf(sp) == 1.0f);

    // Charge blinking animation includes Empty frames
    Particle ch = makeCharge({0, 1, 0}, rng);
    ch.age      = 0.0f;
    CHECK(spriteOf(ch) == SpriteId::Charge0);
    ch.age = ch.lifetime * (1.5f / 7.0f);
    CHECK(spriteOf(ch) == SpriteId::Empty);
    ch.age = ch.lifetime * (6.5f / 7.0f);
    CHECK(spriteOf(ch) == SpriteId::Charge3);

    // WaterCircle is horizontal and fades in the second half
    Particle wc = makeWaterCircle({0, 63, 0}, 0x3F76E4u, rng);
    CHECK(wc.horizontal);
    CHECK(spriteOf(wc) == SpriteId::WaterCircle0);
    CHECK(alphaOf(wc) == 1.0f);
    wc.age = wc.lifetime * 0.8f;
    CHECK(spriteOf(wc) == SpriteId::WaterCircle4);
    CHECK(alphaOf(wc) < 0.8f && alphaOf(wc) > 0.4f);

    // Slime blobs fall and land on groundY
    ParticleSystem sys(4);
    Particle       sl = makeSlimeBlob({0, 10.5f, 0}, 3, 0x88FF79u, 10.0f, rng);
    CHECK(sl.kind == Kind::SlimeBig);
    CHECK(sys.add(sl));
    for (int i = 0; i < 10; ++i) sys.update(0.05f);
    CHECK(sys.size() == 1);
    CHECK(sys.particles()[0].landed);
    CHECK(std::abs(sys.particles()[0].pos.y - 10.08f) < 1e-3f);

    // Capacity bound and expiration cleanup
    sys.clear();
    for (int i = 0; i < 6; ++i) {
        bool const ok = sys.add(makeSparkle({static_cast<float>(i), 0, 0}, rng));
        CHECK(ok == (i < 4));
    }
    CHECK(sys.size() == 4);
    CHECK(sys.count(Kind::Sparkle) == 4);
    for (int i = 0; i < 20; ++i) sys.update(0.05f);
    CHECK(sys.size() == 0);
    CHECK(sys.count(Kind::Sparkle) == 0);

    // Hit particles: bone & feather
    Particle bone = makeHitParticle(Kind::Bone, {0, 5, 0}, 4.0f, rng);
    CHECK(spriteOf(bone) == SpriteId::Bone);
    CHECK(bone.vel.y > 0.0f);
    Particle feather = makeHitParticle(Kind::ColdFeather, {0, 5, 0}, 4.0f, rng);
    CHECK(spriteOf(feather) == SpriteId::ColdFeather);
}

} // namespace

int main() {
    testTypesAndParsing();
    testConfigRules();
    testAtlasIntegrity();
    testParticlesAndAnimations();
    std::cout << gPassed << " passed, " << gFailed << " failed\n";
    return gFailed == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
