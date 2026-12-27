#include "mod/Renderer.h"

#include "core/Atlas.h"
#include "mod/LLCompat.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <optional>
#include <variant>
#include <vector>

#include "ll/api/mod/NativeMod.h"
#include "mc/client/game/IClientInstance.h"
#include "mc/client/game/IMinecraftGame.h"
#include "mc/client/gui/screens/ScreenContext.h"
#include "mc/client/options/IOptionRegistry.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/client/renderer/BaseActorRenderContext.h"
#include "mc/client/renderer/RenderMaterialGroup.h"
#include "mc/client/renderer/SupplementaryFieldAutoGenerationMode.h"
#include "mc/client/renderer/Tessellator.h"
#include "mc/client/renderer/TextureGroup.h"
#include "mc/client/renderer/game/LevelRendererPlayer.h"
#include "mc/deps/core/container/Blob.h"
#include "mc/deps/core/file/PathView.h"
#include "mc/deps/core/image/Image.h"
#include "mc/deps/core/image/ImageFormat.h"
#include "mc/deps/core/image/ImageUsage.h"
#include "mc/deps/core/resource/ResourceFileSystem.h"
#include "mc/deps/core/resource/ResourceLocation.h"
#include "mc/deps/core/string/HashedString.h"
#include "mc/deps/core_graphics/ImageBuffer.h"
#include "mc/deps/core_graphics/TextureSetLayerType.h"
#include "mc/deps/core_graphics/enums/PrimitiveMode.h"
#include "mc/deps/minecraft_renderer/renderer/BedrockTexture.h"
#include "mc/deps/minecraft_renderer/renderer/BedrockTextureData.h"
#include "mc/deps/minecraft_renderer/renderer/IsMissingTexture.h"
#include "mc/deps/minecraft_renderer/renderer/MaterialPtr.h"
#include "mc/deps/minecraft_renderer/renderer/Mesh.h"
#include "mc/deps/minecraft_renderer/renderer/TextureLoadState.h"
#include "mc/deps/minecraft_renderer/renderer/TexturePtr.h"
#include "mc/deps/minecraft_renderer/resources/ClientTexture.h"
#include "mc/deps/minecraft_renderer/resources/OffscreenCaptureDescription.h"
#include "mc/deps/minecraft_renderer/resources/ServerTexture.h"
#include "mc/deps/renderer/Camera.h"
#include "mc/deps/renderer/MatrixStack.h"

using llcompat::raw;

namespace visuality {

namespace {

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

constexpr auto  kCameraLifetime = 250ms;
constexpr float kDrawDistance   = 48.0f;

struct CameraFrame {
    LevelRendererPlayer const* renderer = nullptr;
    Clock::time_point          captured = {};
    Vec                        right    = {1.0f, 0.0f, 0.0f};
    Vec                        up       = {0.0f, 1.0f, 0.0f};
    Vec                        forward  = {0.0f, 0.0f, 1.0f};
};

struct Basis {
    Vec right, up, forward;
};

struct Vertex {
    float x, y, z;
    float r, g, b, a;
    float u = 0.0f, v = 0.0f;
};

class QuadBuilder {
public:
    std::vector<Vertex> vertices;

    void quad(Vertex const& a, Vertex const& b, Vertex const& c, Vertex const& d) {
        vertices.push_back(a);
        vertices.push_back(b);
        vertices.push_back(c);
        vertices.push_back(d);
    }
};

struct AtlasState {
    std::optional<mce::TexturePtr> texture;
    int                            attempts = 0;
    int                            waited   = 0;
};

std::mutex                 gCameraMutex;
std::optional<CameraFrame> gCamera;
Clock::time_point          gLastRender = Clock::now();
AtlasState                 gAtlas;
std::atomic_bool           gModeLogged{false};

ll::mod::NativeMod& self() { return *ll::mod::NativeMod::current(); }

Vec toVec(Vec3 const& v) { return {v.x, v.y, v.z}; }

Vertex vtx(Vec p, std::uint32_t rgb, float alpha, float u = 0.0f, float v = 0.0f) {
    return {
        p.x,
        p.y,
        p.z,
        static_cast<float>((rgb >> 16) & 255u) / 255.0f,
        static_cast<float>((rgb >> 8) & 255u) / 255.0f,
        static_cast<float>(rgb & 255u) / 255.0f,
        std::clamp(alpha, 0.0f, 1.0f),
        u,
        v
    };
}

void emitSpriteQuad(QuadBuilder& out, Vec c, Vec ax, Vec ay, UvRect const& uv, std::uint32_t rgb, float alpha) {
    out.quad(
        vtx(c - ax - ay, rgb, alpha, uv.u0, uv.v1),
        vtx(c + ax - ay, rgb, alpha, uv.u1, uv.v1),
        vtx(c + ax + ay, rgb, alpha, uv.u1, uv.v0),
        vtx(c - ax + ay, rgb, alpha, uv.u0, uv.v0)
    );
}

void emitBillboard(
    QuadBuilder&  out,
    Basis const&  b,
    Vec           c,
    float         half,
    float         angle,
    SpriteId      sprite,
    std::uint32_t rgb,
    float         alpha
) {
    float const cs = std::cos(angle);
    float const sn = std::sin(angle);
    Vec const   ax = (b.right * cs + b.up * sn) * half;
    Vec const   ay = (b.up * cs - b.right * sn) * half;
    emitSpriteQuad(out, c, ax, ay, uvOf(sprite), rgb, alpha);
}

void emitPlainQuad(QuadBuilder& out, Vec c, Vec ax, Vec ay, std::uint32_t rgb, float alpha) {
    out.quad(vtx(c - ax - ay, rgb, alpha), vtx(c + ax - ay, rgb, alpha), vtx(c + ax + ay, rgb, alpha),
             vtx(c - ax + ay, rgb, alpha));
}

ResourceLocation atlasLocation() {
    return ResourceLocation(Core::PathView{"visuality/particles"}, ResourceFileSystem::Raw);
}

bool textureLoaded(mce::TexturePtr const& tex) {
    auto const& data = tex.mClientTexture.get();
    if (!data || data->mIsMissingTexture == IsMissingTexture::Yes) return false;
    auto const state = static_cast<unsigned char>(static_cast<TextureLoadState>(data->mTextureLoadState));
    return (state & static_cast<unsigned char>(TextureLoadState::LoadedBit)) != 0;
}

bool ensureAtlas(BaseActorRenderContext& context) {
    if (gAtlas.texture && textureLoaded(*gAtlas.texture)) {
        gAtlas.attempts = 0;
        gAtlas.waited   = 0;
        return true;
    }
    if (gAtlas.texture && gAtlas.waited < 120) {
        ++gAtlas.waited;
        return false;
    }
    if (gAtlas.attempts >= 3) return false;
    ++gAtlas.attempts;
    gAtlas.waited = 0;
    try {
        auto group = context.mMinecraftGame.getTextureGroup();
        if (!group) return false;
        auto       pixels = buildAtlasRgba();
        mce::Image image(kAtlasWidth, kAtlasHeight, mce::ImageFormat::RGBA8Unorm, mce::ImageUsage::SRGB);
        image.setRawImage(mce::Blob(pixels.data(), pixels.size()));
        group->uploadTexture(atlasLocation(), cg::ImageBuffer(std::move(image)));
        gAtlas.texture.reset();
        gAtlas.texture.emplace(
            group->getTexture(atlasLocation(), false, std::nullopt, cg::TextureSetLayerType::Color)
        );
        if (textureLoaded(*gAtlas.texture)) return true;
    } catch (...) {
        gAtlas.texture.reset();
    }
    if (gAtlas.attempts >= 3) {
        self().getLogger().warn("Could not upload Visuality particle atlas; falling back to plain quads");
    }
    return false;
}

mce::MaterialPtr findMaterial(char const* name) {
    for (auto* group : {&mce::RenderMaterialGroup::common(), &mce::RenderMaterialGroup::switchable()}) {
        mce::MaterialPtr material(*group, HashedString{name});
        if (material.mRenderMaterialInfoPtr) return material;
    }
    return mce::MaterialPtr(mce::RenderMaterialGroup::common(), HashedString{name});
}

using TextureVariant = std::variant<std::monostate, mce::TexturePtr, mce::ClientTexture, mce::ServerTexture>;

bool submit(
    ScreenContext&          screen,
    QuadBuilder const&      quads,
    mce::MaterialPtr const& material,
    bool                    doubleSided,
    mce::TexturePtr const*  texture
) {
    if (quads.vertices.empty() || !material.mRenderMaterialInfoPtr) return false;
    Tessellator batch(screen.tessellator.mBufferResourceService);
    auto const  perQuad = doubleSided ? 8u : 4u;
    auto const  total   = static_cast<unsigned>(quads.vertices.size() / 4) * perQuad;
    batch.begin({}, mce::PrimitiveMode::QuadList, static_cast<int>(total), false);
    auto const& v    = quads.vertices;
    auto        emit = [&](Vertex const& x) {
        batch.color(x.r, x.g, x.b, x.a);
        if (texture) batch.mNextUV[0] = std::optional<glm::vec2>{glm::vec2{x.u, x.v}};
        batch.vertex(x.x, x.y, x.z);
    };
    for (std::size_t i = 0; i + 3 < v.size(); i += 4) {
        for (std::size_t k = 0; k < 4; ++k) emit(v[i + k]);
        if (doubleSided) {
            for (std::size_t k = 4; k-- > 0;) emit(v[i + k]);
        }
    }
    auto mesh = batch.end(Tessellator::UploadMode::Buffered, "Visuality", SupplementaryFieldAutoGenerationMode{});
    if (!mesh.isValid()) return false;
    if (texture) {
        mesh.renderMesh(screen, material, TextureVariant{*texture}, 0, total, OffscreenCaptureDescription{}, nullptr);
    } else {
        mesh.renderMesh(
            screen,
            material,
            gsl::span<mce::ClientTexture const*>{},
            0,
            total,
            OffscreenCaptureDescription{},
            nullptr
        );
    }
    return true;
}

std::optional<Basis> basisFor(LevelRendererPlayer const* renderer, BaseActorRenderContext& context) {
    {
        std::lock_guard lock(gCameraMutex);
        if (gCamera && gCamera->renderer == renderer && Clock::now() - gCamera->captured <= kCameraLifetime) {
            return Basis{gCamera->right, gCamera->up, gCamera->forward};
        }
    }
    auto* player = context.mClientInstance.getLocalPlayer();
    if (!player) return std::nullopt;
    Vec const forward = normalized(toVec(player->getViewVector(context.mFrameAlpha)));
    Vec       right   = cross(forward, Vec{0.0f, 1.0f, 0.0f});
    if (length(right) < 1e-3f) right = Vec{1.0f, 0.0f, 0.0f};
    right = normalized(right);
    return Basis{right, normalized(cross(right, forward)), forward};
}

} // namespace

void ParticleRenderer::captureCamera(LevelRendererPlayer const* renderer, mce::Camera& cam) {
    if (raw(raw(cam.viewMatrixStack).stack).empty()) return;
    auto const& view = raw(raw(cam.viewMatrixStack).top()._m);
    Vec const   right{view[0][0], view[1][0], view[2][0]};
    Vec const   up{view[0][1], view[1][1], view[2][1]};
    Vec const   forward{-view[0][2], -view[1][2], -view[2][2]};
    if (!std::isfinite(right.x) || !std::isfinite(up.y) || length(right) < 0.5f || length(up) < 0.5f) return;
    std::lock_guard lock(gCameraMutex);
    gCamera = CameraFrame{renderer, Clock::now(), normalized(right), normalized(up), normalized(forward)};
}

void ParticleRenderer::render(
    LevelRendererPlayer const* renderer,
    BaseActorRenderContext&    context,
    std::mutex&                stateMutex,
    ParticleSystem&            particles,
    bool                       enabled
) {
    if (!context.mImpl) return;
    Vec const cameraPos = toVec(context.mImpl->mCameraPosition);
    if (!std::isfinite(cameraPos.x) || !std::isfinite(cameraPos.y) || !std::isfinite(cameraPos.z)) return;

    mce::MaterialPtr blend    = findMaterial("particles_blend");
    bool const       textured = blend.mRenderMaterialInfoPtr && ensureAtlas(context);
    if (!gModeLogged.exchange(true)) {
        self().getLogger().info(
            "Visuality renderer: {} (particles_blend {})",
            textured ? "sprites" : "plain fallback",
            blend.mRenderMaterialInfoPtr ? "found" : "missing"
        );
    }

    QuadBuilder billboards;
    QuadBuilder horizontals;
    {
        std::lock_guard lock(stateMutex);
        auto const      now = Clock::now();
        float const     dt  = std::chrono::duration<float>(now - gLastRender).count();
        gLastRender         = now;
        particles.update(dt);
        if (!enabled || particles.size() == 0) return;

        auto basis = basisFor(renderer, context);
        if (!basis) return;

        struct Item {
            Particle const* p;
            Vec             rel;
            float           depth;
        };
        std::vector<Item> items;
        items.reserve(particles.size());
        float const maxSq = kDrawDistance * kDrawDistance;
        for (auto const& p : particles.particles()) {
            Vec const rel = p.pos - cameraPos;
            if (dot(rel, rel) > maxSq) continue;
            float const depth = dot(rel, basis->forward);
            if (depth < -0.5f) continue;
            items.push_back({&p, rel, depth});
        }
        std::sort(items.begin(), items.end(), [](Item const& a, Item const& b) { return a.depth > b.depth; });

        billboards.vertices.reserve(items.size() * 4);
        horizontals.vertices.reserve(items.size() * 2);

        for (auto const& item : items) {
            Particle const& p     = *item.p;
            float const     alpha = alphaOf(p);
            if (alpha <= 0.01f) continue;
            SpriteId const sprite = spriteOf(p);
            if (sprite == SpriteId::Empty) continue;

            if (p.horizontal) {
                Vec const ax{p.size, 0.0f, 0.0f};
                Vec const ay{0.0f, 0.0f, p.size};
                if (textured) emitSpriteQuad(horizontals, item.rel, ax, ay, uvOf(sprite), p.rgb, alpha);
                else emitPlainQuad(horizontals, item.rel, ax, ay, p.rgb, alpha * 0.6f);
            } else {
                if (textured) {
                    emitBillboard(billboards, *basis, item.rel, p.size, p.roll, sprite, p.rgb, alpha);
                } else {
                    float const cs = std::cos(p.roll);
                    float const sn = std::sin(p.roll);
                    Vec const   ax = (basis->right * cs + basis->up * sn) * (p.size * 0.6f);
                    Vec const   ay = (basis->up * cs - basis->right * sn) * (p.size * 0.6f);
                    emitPlainQuad(billboards, item.rel, ax, ay, p.rgb, alpha);
                }
            }
        }
    }

    ScreenContext& screen = context.mScreenContext;
    if (textured) {
        submit(screen, horizontals, blend, true, &*gAtlas.texture);
        submit(screen, billboards, blend, false, &*gAtlas.texture);
        return;
    }

    mce::MaterialPtr fallback = findMaterial("lightning");
    submit(screen, horizontals, fallback, true, nullptr);
    submit(screen, billboards, fallback, false, nullptr);
}

void ParticleRenderer::reset() {
    {
        std::lock_guard lock(gCameraMutex);
        gCamera.reset();
    }
    gAtlas.texture.reset();
    gAtlas.attempts = 0;
    gAtlas.waited   = 0;
    gModeLogged.store(false);
}

} // namespace visuality
