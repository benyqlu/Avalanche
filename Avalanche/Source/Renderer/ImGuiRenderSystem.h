#pragma once

#include <memory>

#include "RenderSystem.h"

struct ImGuiContext;
class RenderPass;
class Window;

// Owns the presentation pass and ImGui resources; widget construction stays in the editor.
class ImGuiRenderSystem final : public RenderSystem
{
public:
    explicit ImGuiRenderSystem(Window& window);
    ~ImGuiRenderSystem() override;

    void Render(const RenderFrameContext& frame) override;
    vk::RenderPass GetRenderPass() const;

private:
    void InitImGui();
    void Begin(const RenderFrameContext& frame) const;
    void End(const RenderFrameContext& frame) const;

    Window& m_Window;
    std::unique_ptr<RenderPass> m_RenderPass;
    vk::DescriptorPool m_ImGuiPool = VK_NULL_HANDLE;
    ImGuiContext* m_ImGuiContext = nullptr;
};
