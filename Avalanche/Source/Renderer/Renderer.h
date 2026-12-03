#pragma once

#include <memory>
#include <vulkan/vulkan.hpp>

class Camera;
class ImGuiRenderSystem;
class Scene;
class ShadowMapRenderSystem;
class ViewportRenderSystem;
class Window;

class Renderer
{
public:
    Renderer();
    Renderer(Window* window, const vk::Extent2D& viewportExtent);
    ~Renderer();

    void Render(const Camera& camera, const Scene& scene);

    void OnResize(vk::Extent2D extent) const;
    void* GetViewportTextureID() const;

private:
    bool BeginFrame();
    void EndFrame() const;
    void AllocateCommandBuffer();
    void CreateSemaphores();
    void CreateFence();

private:
    Window* m_Window = nullptr;
    uint32_t m_ImageIndex = 0;

    // ImGui outlives the viewport textures registered with its backend; the
    // viewport also releases its descriptors before the shadow resources.
    std::unique_ptr<ImGuiRenderSystem> m_ImGuiRenderSystem;
    std::unique_ptr<ShadowMapRenderSystem> m_ShadowMapRenderSystem;
    std::unique_ptr<ViewportRenderSystem> m_ViewportRenderSystem;

    vk::CommandBuffer m_CommandBuffer = VK_NULL_HANDLE;
    vk::Semaphore m_RenderSemaphore = VK_NULL_HANDLE, m_PresentSemaphore = VK_NULL_HANDLE;
    vk::Fence m_Fence = VK_NULL_HANDLE;
};
