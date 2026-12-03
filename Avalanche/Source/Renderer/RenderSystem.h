#pragma once

#include <vulkan/vulkan.hpp>

class Camera;
class Scene;

struct RenderFrameContext
{
    vk::CommandBuffer CommandBuffer;
    const Camera& ViewCamera;
    const Scene& SceneData;
    uint32_t ImageIndex = 0;
};

// Records into an already-begun command buffer. The caller waits for the previous
// frame before invoking a system, so its per-frame resources can be updated safely.
// Each concrete system owns its pass and keeps Begin/End internal. Scene inputs
// are used by the shadow and viewport systems; ImGui only needs the frame target.
class RenderSystem
{
public:
    virtual ~RenderSystem() = default;

    virtual void Render(const RenderFrameContext& frame) = 0;

    RenderSystem(const RenderSystem&) = delete;
    RenderSystem& operator=(const RenderSystem&) = delete;

protected:
    RenderSystem() = default;
};
