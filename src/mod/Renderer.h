#pragma once

#include "core/Particles.h"
#include "core/Types.h"

#include <mutex>

class BaseActorRenderContext;
class LevelRendererPlayer;
namespace mce {
class Camera;
}

namespace visuality {

class ParticleRenderer {
public:
    void captureCamera(LevelRendererPlayer const* renderer, mce::Camera& cam);
    void render(
        LevelRendererPlayer const* renderer,
        BaseActorRenderContext&    context,
        std::mutex&                stateMutex,
        ParticleSystem&            particles,
        bool                       enabled
    );
    void reset();
};

} // namespace visuality
