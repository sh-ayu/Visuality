// Visuality for Minecraft Bedrock (LeviLamina Client)
// Faithful port of Visuality by Alexey Belyaev (MIT License).
//
// Strictly client-side cosmetic particles: no packets are sent or modified,
// no gameplay state is written, and no resource pack is required.

#include "core/Config.h"
#include "core/Particles.h"
#include "core/Types.h"
#include "mod/Renderer.h"
#include "mod/LLCompat.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <exception>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

#include "ll/api/Config.h"
#include "ll/api/event/EventBus.h"
#include "ll/api/event/world/ClientLevelTickEvent.h"
#include "ll/api/memory/Hook.h"
#include "ll/api/mod/NativeMod.h"
#include "ll/api/mod/RegisterHelper.h"
#include "ll/api/service/TargetedBedrock.h"
#include "mc/client/game/ClientInstance.h"
#include "mc/client/network/ClientNetworkHandler.h"
#include "mc/client/options/IOptionRegistry.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/client/renderer/BaseActorRenderContext.h"
#include "mc/client/renderer/game/LevelRendererPlayer.h"
#include "mc/deps/renderer/Camera.h"
#include "mc/deps/shared_types/legacy/actor/ArmorSlot.h"
#include "mc/network/packet/ActorEventPacket.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/ActorDefinitionIdentifier.h"
#include "mc/world/actor/ActorEvent.h"
#include "mc/world/actor/ActorFlags.h"
#include "mc/world/actor/ActorType.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/level/BlockPos.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/Weather.h"
#include "mc/world/level/biome/Biome.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/level/block/BlockType.h"
#include "mc/world/level/block/VanillaStates.h"
#include "mc/world/level/dimension/Dimension.h"

namespace visuality {

namespace {

using namespace std::chrono_literals;
using ArmorSlot = SharedTypes::Legacy::ArmorSlot;

constexpr float         kActorRange          = 32.0f;
constexpr int           kMaxBlockSources     = 320;
constexpr int           kSourceRecheckTicks  = 40;
constexpr int           kConfigPollTicks     = 40;
constexpr int           kPruneTicks          = 100;
constexpr std::uint32_t kDefaultWaterRgb     = 0x3F76E4u;

struct BlockSourceEntry {
    BlockKind    kind      = BlockKind::None;
    int          x         = 0;
    int          y         = 0;
    int          z         = 0;
    std::int64_t checkedAt = 0;
};

struct TrackedActor {
    int          health   = -1;
    bool         onGround = true;
    std::int64_t seenAt   = 0;
};

std::mutex                                      gStateMutex;
std::mutex                                      gEventMutex;
Config                                          gConfig;
ConfigRules                                     gRules;
ParticleSystem                                  gParticles(800);
ParticleRenderer                                gRenderer;
Rng                                             gRng(0x7150a117ULL);
Cooldowns                                       gCooldowns;
std::unordered_map<std::uint64_t, BlockSourceEntry> gBlockSources;
std::unordered_map<std::uint64_t, TrackedActor> gTracked;
std::unordered_map<void const*, BlockKind>      gBlockKindCache;
std::vector<std::uint64_t>                      gPendingHurts;
std::vector<Particle>                           gSpawnBuffer;
std::int64_t                                    gTicks        = 0;
void const*                                     gLastLevel    = nullptr;
int                                             gLastDim      = -1;
std::filesystem::path                           gConfigPath;
std::filesystem::file_time_type                 gConfigStamp{};

std::atomic_bool gActive{false};
std::atomic_int  gInFlight{0};
std::atomic_bool gRenderErrorLogged{false};
std::atomic_bool gTickErrorLogged{false};

struct FlightGuard {
    bool entered = false;

    FlightGuard() {
        if (!gActive.load(std::memory_order_acquire)) return;
        gInFlight.fetch_add(1, std::memory_order_acq_rel);
        if (!gActive.load(std::memory_order_acquire)) {
            gInFlight.fetch_sub(1, std::memory_order_acq_rel);
            return;
        }
        entered = true;
    }

    ~FlightGuard() {
        if (entered) gInFlight.fetch_sub(1, std::memory_order_acq_rel);
    }

    explicit operator bool() const { return entered; }
};

ll::mod::NativeMod& self() { return *ll::mod::NativeMod::current(); }

Vec toVec(Vec3 const& v) { return {v.x, v.y, v.z}; }

std::uint64_t eventKey(Kind kind, std::uint64_t id) {
    return (static_cast<std::uint64_t>(kind) << 58) ^ id;
}

bool isSolidBlock(Block const& block) {
    return llcompat::raw(block.mCachedComponentData).mIsSolid && !block.isAir();
}

// Caller holds gStateMutex.
void loadSettings() {
    Config loaded;
    try {
        std::filesystem::create_directories(gConfigPath.parent_path());
        bool const upToDate = ll::config::loadConfig(loaded, gConfigPath);
        clampConfig(loaded);
        if (!upToDate) ll::config::saveConfig(loaded, gConfigPath);
        std::error_code ec;
        gConfigStamp = std::filesystem::last_write_time(gConfigPath, ec);
    } catch (std::exception const& err) {
        self().getLogger().warn("Visuality is using default settings: {}", err.what());
        loaded = Config{};
    }
    gConfig = std::move(loaded);
    gRules.rebuild(gConfig);
    gBlockKindCache.clear();
    gBlockSources.clear();
    gParticles.setCapacity(static_cast<std::size_t>(gConfig.maxParticles));
}

// Caller holds gStateMutex.
void reloadIfChanged() {
    std::error_code ec;
    auto const      stamp = std::filesystem::last_write_time(gConfigPath, ec);
    if (ec || stamp == gConfigStamp) return;
    loadSettings();
    self().getLogger().info("Reloaded settings from {}", gConfigPath.string());
}

BlockKind blockKindOf(Block const& block) {
    void const* key = &block.getBlockType();
    if (auto it = gBlockKindCache.find(key); it != gBlockKindCache.end()) return it->second;
    auto const kind = gRules.classifyBlock(block.getTypeName());
    gBlockKindCache.emplace(key, kind);
    return kind;
}

float groundBelow(BlockSource const& region, float x, float y, float z) {
    int const bx = static_cast<int>(std::floor(x));
    int const bz = static_cast<int>(std::floor(z));
    int const by = static_cast<int>(std::floor(y + 0.25f));
    for (int dy = 0; dy >= -6; --dy) {
        if (isSolidBlock(region.getBlock(BlockPos{bx, by + dy, bz}))) {
            return static_cast<float>(by + dy + 1);
        }
    }
    return kNoGround;
}

std::uint32_t waterColorAt(BlockSource const& region, BlockPos const& pos) {
    if (!gConfig.waterCirclesColored) return 0xFFFFFFu;
    try {
        auto const&   biome = region.getBiome(pos);
        std::uint32_t raw   = static_cast<std::uint32_t>(biome.mMapWaterColor);
        std::uint32_t rgb   = raw & 0xFFFFFFu;
        if (rgb != 0u) return rgb;
    } catch (...) {
    }
    return kDefaultWaterRgb;
}

bool isFullWaterBlock(Block const& block) {
    if (blockKindOf(block) != BlockKind::Water) return false;
    auto const depth = block.getState<int>(VanillaStates::LiquidDepth());
    return !depth.has_value() || *depth == 0;
}

void emitWaterCircles(LocalPlayer& player, ClientInstance& client) {
    if (!gConfig.waterCirclesEnabled || gConfig.waterCirclesDensity <= 0 || gConfig.waterCirclesRadius <= 0) return;
    if (static_cast<int>(player.getDimensionId()) != 0) return; // Overworld only
    if (client.isShowingMenu()) return;

    auto& dimension = player.getDimension();
    auto const* weather = dimension.mWeather.get();
    if (!weather || weather->mRainLevel <= 0.2f) return;

    auto const& region = player.getDimensionBlockSourceConst();
    Vec const   pos    = toVec(player.getPosition());
    // Skip when player's eyes are underwater.
    BlockPos const eyePos{
        static_cast<int>(std::floor(pos.x)),
        static_cast<int>(std::floor(pos.y + 1.5f)),
        static_cast<int>(std::floor(pos.z))
    };
    if (blockKindOf(region.getBlock(eyePos)) == BlockKind::Water) return;

    int const scaledDensity = std::max(
        1,
        static_cast<int>(std::lround(static_cast<float>(gConfig.waterCirclesDensity) * std::max(gConfig.density, 0.0f)))
    );
    if (gConfig.density <= 0.0f) return;

    int const radius = gConfig.waterCirclesRadius;
    int const count  = gRng.nextInt(scaledDensity) + (scaledDensity / 2);

    for (int i = 0; i <= count; ++i) {
        int const x = static_cast<int>(std::floor(pos.x)) + gRng.nextInt(radius * 2 + 1) - radius;
        int const z = static_cast<int>(std::floor(pos.z)) + gRng.nextInt(radius * 2 + 1) - radius;
        BlockPos const topPos = region.getHeightmapPos(BlockPos{x, static_cast<int>(std::floor(pos.y)), z});
        if (topPos.y <= -63 || topPos.y > 320) continue;

        BlockPos const below{topPos.x, topPos.y - 1, topPos.z};
        if (!region.getBlock(topPos).isAir()) continue;
        if (!isFullWaterBlock(region.getBlock(below))) continue;

        auto const& biome = region.getBiome(topPos);
        if (!biome.mRain || biome.getTemperature(region, topPos) < 0.15f) continue;

        // Place just above Bedrock's 7/8-height source water surface to avoid clipping or floating.
        Vec const emitAt{
            static_cast<float>(topPos.x) + gRng.nextFloat(),
            static_cast<float>(topPos.y) - 0.10f,
            static_cast<float>(topPos.z) + gRng.nextFloat()
        };
        gSpawnBuffer.push_back(makeWaterCircle(emitAt, waterColorAt(region, below), gRng));
    }
}

bool blockSourceEnabled(BlockKind kind) {
    switch (kind) {
    case BlockKind::AmethystCluster:
        return gConfig.sparkleEnabled;
    case BlockKind::ShinyBlock:
        return gConfig.shinyBlocksEnabled;
    case BlockKind::SoulBlock:
        return gConfig.soulEnabled;
    default:
        return false;
    }
}

void emitFromBlockSource(BlockSource const& region, BlockSourceEntry const& src) {
    float const d = gConfig.density;
    if (d <= 0.0f) return;

    switch (src.kind) {
    case BlockKind::AmethystCluster: {
        // Matches AmethystClusterMixin: animateTick fires rarely per block (~1/20..1/30 ticks) with 50% chance.
        if (gRng.chance(0.025f * d)) {
            Vec const at{
                static_cast<float>(src.x) + gRng.nextFloat(),
                static_cast<float>(src.y) + gRng.nextFloat(),
                static_cast<float>(src.z) + gRng.nextFloat()
            };
            gSpawnBuffer.push_back(makeSparkle(at, gRng));
        }
        break;
    }
    case BlockKind::ShinyBlock: {
        // Matches BlockMixin: emit on non-solid adjacent faces at 0.5 + 0.5625 * step.
        if (!gRng.chance(0.020f * d)) break;
        static constexpr std::array<std::array<int, 3>, 6> kDirs{{
            {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1},
        }};
        for (auto const& dir : kDirs) {
            BlockPos const adj{src.x + dir[0], src.y + dir[1], src.z + dir[2]};
            if (isSolidBlock(region.getBlock(adj))) continue;
            if (!gRng.chance(0.25f)) continue;
            float const x = dir[0] != 0 ? (0.5f + 0.5625f * static_cast<float>(dir[0])) : gRng.nextFloat();
            float const y = dir[1] != 0 ? (0.5f + 0.5625f * static_cast<float>(dir[1])) : gRng.nextFloat();
            float const z = dir[2] != 0 ? (0.5f + 0.5625f * static_cast<float>(dir[2])) : gRng.nextFloat();
            gSpawnBuffer.push_back(makeSparkle(
                {static_cast<float>(src.x) + x, static_cast<float>(src.y) + y, static_cast<float>(src.z) + z},
                gRng
            ));
        }
        break;
    }
    case BlockKind::SoulBlock: {
        if (!gRng.chance(0.0025f * d)) break;
        if (!region.getBlock(BlockPos{src.x, src.y + 1, src.z}).isAir()) break;
        Vec const at{
            static_cast<float>(src.x) + gRng.nextFloat(),
            static_cast<float>(src.y) + 1.1f,
            static_cast<float>(src.z) + gRng.nextFloat()
        };
        gSpawnBuffer.push_back(makeSoul(at, gRng));
        break;
    }
    default:
        break;
    }
}

void sampleBlocks(LocalPlayer& player) {
    if (!gConfig.sparkleEnabled && !gConfig.shinyBlocksEnabled && !gConfig.soulEnabled) return;
    auto const& region  = player.getDimensionBlockSourceConst();
    Vec const   center  = toVec(player.getPosition());
    float const radius  = static_cast<float>(gConfig.blockRadius);
    int const   samples = static_cast<int>(180.0f * std::max(gConfig.density, 0.25f));

    for (int i = 0; i < samples; ++i) {
        int const x = static_cast<int>(std::floor(center.x + gRng.range(-radius, radius)));
        int const y = static_cast<int>(std::floor(center.y + gRng.range(-radius * 0.6f, radius * 0.6f)));
        int const z = static_cast<int>(std::floor(center.z + gRng.range(-radius, radius)));
        if (y < -64 || y > 320) continue;

        auto const kind = blockKindOf(region.getBlock(BlockPos{x, y, z}));
        if (!blockSourceEnabled(kind)) continue;

        std::uint64_t const key = blockKey(x, y, z);
        if (gBlockSources.contains(key) || static_cast<int>(gBlockSources.size()) >= kMaxBlockSources) continue;
        gBlockSources.emplace(key, BlockSourceEntry{kind, x, y, z, gTicks});
    }

    float const keepSq = (radius + 4.0f) * (radius + 4.0f);
    for (auto it = gBlockSources.begin(); it != gBlockSources.end();) {
        auto& src    = it->second;
        Vec const off{static_cast<float>(src.x) + 0.5f - center.x, static_cast<float>(src.y) + 0.5f - center.y,
                      static_cast<float>(src.z) + 0.5f - center.z};
        bool keep = dot(off, off) <= keepSq && blockSourceEnabled(src.kind);
        if (keep && gTicks - src.checkedAt >= kSourceRecheckTicks) {
            keep          = blockKindOf(region.getBlock(BlockPos{src.x, src.y, src.z})) == src.kind;
            src.checkedAt = gTicks;
        }
        if (!keep) {
            it = gBlockSources.erase(it);
            continue;
        }
        emitFromBlockSource(region, src);
        ++it;
    }
}

void emitHitBurst(Actor const& actor, BlockSource const& region) {
    if (!gConfig.hitParticlesEnabled || gConfig.density <= 0.0f) return;
    auto const& idStr = llcompat::raw(actor.getActorIdentifier().mCanonicalName).getString();
    auto        kind  = gRules.hitParticleFor(idStr);
    if (!kind) return;

    std::uint64_t const rid = actor.getRuntimeID().rawID;
    if (!gCooldowns.ready(eventKey(*kind, rid), gTicks, 8)) return;

    // Chicken climate variant support when feather is configured.
    Kind emitKind = *kind;
    if (emitKind == Kind::Feather && actor.isType(ActorType::Chicken)) {
        int const variant = actor.getVariant();
        if (variant == 1) emitKind = Kind::WarmFeather;
        else if (variant == 2) emitKind = Kind::ColdFeather;
    }

    auto const& box    = actor.getAABB();
    Vec const   pos    = toVec(actor.getPosition());
    float       height = box.max.y - box.min.y;
    height             = (height < 1.0f) ? 1.0f : (height + 0.5f);
    float const ground = groundBelow(region, pos.x, box.min.y, pos.z);

    int const baseCount = 3 + gRng.nextInt(4);
    int const count     = std::clamp(
        static_cast<int>(std::lround(static_cast<float>(baseCount) * gConfig.density)),
        1,
        12
    );
    for (int i = 0; i < count; ++i) {
        float const randH = static_cast<float>(gRng.nextInt(std::max(1, static_cast<int>(height * 10.0f)))) * 0.1f;
        Vec const   at{pos.x, box.min.y + 0.2f + randH, pos.z};
        gSpawnBuffer.push_back(makeHitParticle(emitKind, at, ground, gRng));
    }
}

void emitShinyArmorSparkles(Actor const& actor, bool isLocalFirstPerson) {
    if (!gConfig.shinyArmorEnabled || gConfig.density <= 0.0f) return;
    if (isLocalFirstPerson || actor.isInvisible()) return;
    if (actor.isType(ActorType::Zombie) && actor.isBaby()) return;

    std::array<float, 4> heights{};
    int                  count = 0;

    auto checkSlot = [&](ArmorSlot slot, float h) {
        auto const& item = actor.getArmor(slot);
        if (!item.isNull() && gRules.isShinyArmor(item.getTypeName())) {
            heights[static_cast<std::size_t>(count++)] = h;
        }
    };

    checkSlot(ArmorSlot::Feet, 0.25f);
    checkSlot(ArmorSlot::Legs, 0.65f);
    checkSlot(ArmorSlot::Torso, 1.10f);
    checkSlot(ArmorSlot::Head, actor.isSneaking() ? 1.65f : 1.85f);

    if (count == 0) return;

    int const denom = std::max(2, 20 - count * 2);
    if (!gRng.chance(gConfig.density / static_cast<float>(denom))) return;

    float const h   = heights[static_cast<std::size_t>(gRng.nextInt(count))];
    Vec const   pos = toVec(actor.getPosition());
    Vec const   at{
        pos.x + (gRng.nextFloat() - 0.5f),
        pos.y + h + (gRng.nextFloat() * 2.0f - 1.0f) * 0.2f,
        pos.z + (gRng.nextFloat() - 0.5f)
    };
    gSpawnBuffer.push_back(makeSparkle(at, gRng));
}

void scanActors(LocalPlayer& player, Level& level, ClientInstance& client) {
    Vec const   center        = toVec(player.getPosition());
    auto const& dim           = player.getDimension();
    auto const& region        = player.getDimensionBlockSourceConst();
    float const rangeSq       = kActorRange * kActorRange;
    bool const  firstPerson   = client.getOptions().getPlayerViewPerspective() == 0;

    for (auto* actor : level.getRuntimeActorList()) {
        if (!actor || &actor->getDimension() != &dim || !actor->isAlive()) continue;
        Vec const pos    = toVec(actor->getPosition());
        Vec const offset = pos - center;
        if (dot(offset, offset) > rangeSq) continue;

        std::uint64_t const rid = actor->getRuntimeID().rawID;

        // 1. Shiny Armor sparkles
        emitShinyArmorSparkles(*actor, actor == &player && firstPerson);

        // 2. Charged Creeper electrical sparks
        if (gConfig.chargeEnabled && gConfig.density > 0.0f && actor->isType(ActorType::Creeper)
            && actor->getStatusFlag(ActorFlags::Powered)) {
            if (gRng.chance(0.05f * gConfig.density)) {
                Vec const at{
                    pos.x + (gRng.nextFloat() * 2.0f - 1.0f),
                    pos.y + 1.0f + gRng.nextFloat(),
                    pos.z + (gRng.nextFloat() * 2.0f - 1.0f)
                };
                gSpawnBuffer.push_back(makeCharge(at, gRng));
            }
        }

        // 3. Soul sprint particles on soul sand / soul soil
        if (gConfig.soulEnabled && gConfig.density > 0.0f && actor->isSprinting() && actor->isOnGround()) {
            auto const& box = actor->getAABB();
            BlockPos const under{
                static_cast<int>(std::floor(pos.x)),
                static_cast<int>(std::floor(box.min.y - 0.2f)),
                static_cast<int>(std::floor(pos.z))
            };
            if (blockKindOf(region.getBlock(under)) == BlockKind::SoulBlock && gRng.chance(0.2f * gConfig.density)) {
                gSpawnBuffer.push_back(makeSoul({pos.x, box.min.y + 0.1f, pos.z}, gRng));
            }
        }

        // 4. Slime landing blobs & health-based hit fallback
        bool const isSlime   = actor->isType(ActorType::Slime);
        bool const isHitMob  = gConfig.hitParticlesEnabled
                            && gRules.hitParticleFor(llcompat::raw(actor->getActorIdentifier().mCanonicalName).getString()).has_value();

        if (!isSlime && !isHitMob) continue;

        auto&      state = gTracked[rid];
        bool const first = state.seenAt == 0;

        if (isHitMob) {
            int const hp = actor->getHealth();
            if (!first && state.health > 0 && hp < state.health) {
                emitHitBurst(*actor, region);
            }
            state.health = hp;
        }

        if (isSlime && gConfig.slimeEnabled && gConfig.density > 0.0f) {
            bool const onGround = actor->isOnGround();
            if (!first && onGround && !state.onGround && !actor->isInWater()
                && gCooldowns.ready(eventKey(Kind::SlimeSmall, rid), gTicks, 6)) {
                auto const& box   = actor->getAABB();
                float const width = box.max.x - box.min.x;
                int const   tier  = (width < 0.8f) ? 1 : (width < 1.5f ? 2 : 3);
                float const gnd   = groundBelow(region, pos.x, box.min.y, pos.z);
                int const   count = std::clamp(
                    static_cast<int>(std::lround(static_cast<float>(tier * 2 + 2) * gConfig.density)),
                    1,
                    12
                );
                for (int i = 0; i < count; ++i) {
                    float const angle = gRng.nextFloat() * 6.2831853f;
                    float const dist  = gRng.nextFloat() * (width * 0.45f);
                    Vec const   at{pos.x + std::cos(angle) * dist, box.min.y + 0.12f, pos.z + std::sin(angle) * dist};
                    gSpawnBuffer.push_back(makeSlimeBlob(at, tier, gRules.slimeRgb(), gnd, gRng));
                }
            }
            state.onGround = onGround;
        }
        state.seenAt = gTicks;
    }
}

void handlePendingHurts(LocalPlayer& player, Level& level) {
    std::vector<std::uint64_t> hurts;
    {
        std::lock_guard lock(gEventMutex);
        hurts.swap(gPendingHurts);
    }
    if (hurts.empty() || !gConfig.hitParticlesEnabled) return;
    auto const& region = player.getDimensionBlockSourceConst();
    auto const& dim    = player.getDimension();
    for (auto rid : hurts) {
        auto* actor = level.getRuntimeEntity(ActorRuntimeID{rid}, false);
        if (actor && &actor->getDimension() == &dim) {
            emitHitBurst(*actor, region);
        }
    }
}

void tick(Level& eventLevel) {
    auto client = ll::service::getClientInstance();
    if (!client) return;
    auto* player = client->getLocalPlayer();
    if (!player) return;
    Level& level = player->getLevel();
    if (&eventLevel != &level) return;

    std::lock_guard lock(gStateMutex);
    ++gTicks;
    if (gTicks % kConfigPollTicks == 0) reloadIfChanged();

    int const dim = static_cast<int>(player->getDimensionId());
    if (&level != gLastLevel || dim != gLastDim) {
        gParticles.clear();
        gBlockSources.clear();
        gTracked.clear();
        gBlockKindCache.clear();
        {
            std::lock_guard ev(gEventMutex);
            gPendingHurts.clear();
        }
        gLastLevel = &level;
        gLastDim   = dim;
    }

    if (!gConfig.enabled) return;

    gSpawnBuffer.clear();
    handlePendingHurts(*player, level);
    emitWaterCircles(*player, *client);
    sampleBlocks(*player);
    scanActors(*player, level, *client);
    for (auto const& p : gSpawnBuffer) {
        if (!gParticles.add(p)) break;
    }
    gSpawnBuffer.clear();

    if (gConfig.debug && gTicks % kPruneTicks == 0) {
        self().getLogger().info(
            "[debug] particles {} (sparkle {}, soul {}, charge {}, circle {}, slime {}, hit {}); blockSources {}",
            gParticles.size(),
            gParticles.count(Kind::Sparkle),
            gParticles.count(Kind::Soul),
            gParticles.count(Kind::Charge),
            gParticles.count(Kind::WaterCircle),
            gParticles.count(Kind::SlimeSmall) + gParticles.count(Kind::SlimeMedium) + gParticles.count(Kind::SlimeBig),
            gParticles.count(Kind::Bone) + gParticles.count(Kind::WitherBone) + gParticles.count(Kind::Emerald)
                + gParticles.count(Kind::Feather) + gParticles.count(Kind::ColdFeather)
                + gParticles.count(Kind::WarmFeather),
            gBlockSources.size()
        );
    }

    if (gTicks % kPruneTicks == 0) {
        gCooldowns.prune(gTicks, 400);
        for (auto it = gTracked.begin(); it != gTracked.end();) {
            if (gTicks - it->second.seenAt > 60) it = gTracked.erase(it);
            else ++it;
        }
    }
}

// ---------------------------------------------------------------------------
// Hooks

LL_TYPE_INSTANCE_HOOK(
    CaptureCamera,
    ll::memory::HookPriority::Highest,
    LevelRendererPlayer,
    &LevelRendererPlayer::setupCamera,
    void,
    mce::Camera& cam,
    float        alpha
) {
    origin(cam, alpha);
    FlightGuard guard;
    if (!guard) return;
    gRenderer.captureCamera(this, cam);
}

LL_TYPE_INSTANCE_HOOK(
    RenderEffects,
    ll::memory::HookPriority::Normal,
    LevelRendererPlayer,
    &LevelRendererPlayer::$renderEntityEffects,
    void,
    BaseActorRenderContext& context
) {
    origin(context);
    FlightGuard guard;
    if (!guard) return;
    try {
        gRenderer.render(this, context, gStateMutex, gParticles, gConfig.enabled);
    } catch (std::exception const& err) {
        if (!gRenderErrorLogged.exchange(true)) self().getLogger().error("Visuality render failed: {}", err.what());
    } catch (...) {
        if (!gRenderErrorLogged.exchange(true)) self().getLogger().error("Visuality render failed");
    }
}

LL_TYPE_INSTANCE_HOOK(
    ActorEventHook,
    ll::memory::HookPriority::Normal,
    ClientNetworkHandler,
    &ClientNetworkHandler::$handle,
    void,
    NetworkIdentifier const& source,
    ActorEventPacket const&  packet
) {
    {
        FlightGuard guard;
        if (guard && packet.mEventId == ActorEvent::Hurt) {
            std::lock_guard lock(gEventMutex);
            if (gPendingHurts.size() < 64) gPendingHurts.push_back(llcompat::raw(packet.mRuntimeId).rawID);
        }
    }
    origin(source, packet);
}

} // namespace

class Mod {
public:
    bool load() {
        gConfigPath = self().getConfigDir() / "config.json";
        std::lock_guard lock(gStateMutex);
        loadSettings();
        return true;
    }

    bool enable() {
        auto& logger   = self().getLogger();
        cameraHooked_  = CaptureCamera::hook() == 0;
        renderHooked_  = RenderEffects::hook() == 0;
        if (!renderHooked_) {
            logger.error("Could not hook LevelRendererPlayer::$renderEntityEffects; Visuality stays disabled");
            disable();
            return false;
        }
        if (!cameraHooked_) {
            logger.warn("Camera hook unavailable; billboards will fall back to player view vector");
        }
        actorEventHooked_ = ActorEventHook::hook() == 0;
        if (!actorEventHooked_) {
            logger.warn("ActorEventPacket hook unavailable; hit particles will rely on health changes");
        }

        tickListener_ = ll::event::EventBus::getInstance().emplaceListener<ll::event::ClientLevelTickEvent>(
            [](ll::event::ClientLevelTickEvent& event) {
                FlightGuard guard;
                if (!guard) return;
                try {
                    tick(event.level());
                } catch (std::exception const& err) {
                    if (!gTickErrorLogged.exchange(true)) {
                        self().getLogger().error("Visuality tick failed: {}", err.what());
                    }
                } catch (...) {
                    if (!gTickErrorLogged.exchange(true)) {
                        self().getLogger().error("Visuality tick failed");
                    }
                }
            },
            ll::event::EventPriority::Normal,
            ll::mod::NativeMod::current()
        );
        if (!tickListener_) {
            logger.error("Could not register ClientLevelTickEvent listener");
            disable();
            return false;
        }

        gRenderErrorLogged.store(false);
        gTickErrorLogged.store(false);
        gActive.store(true, std::memory_order_release);
        logger.info("Visuality enabled; settings in {}", gConfigPath.string());
        return true;
    }

    bool disable() {
        gActive.store(false, std::memory_order_release);

        if (tickListener_) {
            ll::event::EventBus::getInstance().removeListener<ll::event::ClientLevelTickEvent>(
                std::exchange(tickListener_, {})
            );
        }

        // Wait for any in-flight hook or tick callbacks to finish before unhooking (no locks held).
        auto const deadline = std::chrono::steady_clock::now() + 500ms;
        while (gInFlight.load(std::memory_order_acquire) > 0 && std::chrono::steady_clock::now() < deadline) {
            std::this_thread::sleep_for(1ms);
        }

        if (actorEventHooked_) ActorEventHook::unhook();
        if (renderHooked_) RenderEffects::unhook();
        if (cameraHooked_) CaptureCamera::unhook();
        actorEventHooked_ = renderHooked_ = cameraHooked_ = false;

        gRenderer.reset();
        {
            std::lock_guard lock(gStateMutex);
            gParticles.clear();
            gBlockSources.clear();
            gTracked.clear();
            gBlockKindCache.clear();
            gLastLevel = nullptr;
            gLastDim   = -1;
        }
        {
            std::lock_guard lock(gEventMutex);
            gPendingHurts.clear();
        }
        return true;
    }

private:
    ll::event::ListenerPtr tickListener_;
    bool                   cameraHooked_     = false;
    bool                   renderHooked_     = false;
    bool                   actorEventHooked_ = false;
};

Mod entry;

} // namespace visuality

LL_REGISTER_MOD(visuality::Mod, visuality::entry)
