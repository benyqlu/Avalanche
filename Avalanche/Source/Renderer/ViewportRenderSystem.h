#pragma once

#include <memory>
#include <glm/glm.hpp>

#include "RenderSystem.h"

class Buffer;
class DescriptorSet;
class Pipeline;
class RenderTarget;
class ShadowMapRenderSystem;

class ViewportRenderSystem final : public RenderSystem
{
public:
    ViewportRenderSystem(vk::Format colorFormat, vk::Extent2D extent, const ShadowMapRenderSystem& shadowSystem);
    ~ViewportRenderSystem() override;

    void Render(const RenderFrameContext& frame) override;
    void OnResize(vk::Extent2D extent);
    void* GetViewportTextureID() const;

private:
    void Begin(const RenderFrameContext& frame) const;
    void End(const RenderFrameContext& frame) const;
    void UpdateUniforms(const RenderFrameContext& frame);
    void DrawMeshes(const RenderFrameContext& frame) const;
    void DrawBillboards(const RenderFrameContext& frame) const;

    struct MainPushConstant
    {
        glm::mat4 Model{};
        glm::mat4 NormalMat{};
    };

    struct BillboardPushConstant
    {
        glm::vec3 Position{};
    };

    struct CameraDataVert
    {
        glm::mat4 Projection{};
        glm::mat4 View{};
        glm::mat4 ViewProjection{};
    };

    struct CameraDataFrag
    {
        alignas(16) glm::vec3 Position{};
    };

    struct PointLightData
    {
        struct PointLight
        {
            alignas(16) glm::vec3 Position{};
            alignas(16) glm::vec3 Color{};
        } Lights[16]{};
        uint32_t Count = 0;
    };
    
    std::unique_ptr<RenderTarget> m_RenderTarget;
    std::unique_ptr<Pipeline> m_MainPipeline;
    std::unique_ptr<Pipeline> m_BillboardPipeline;
    std::unique_ptr<Buffer> m_CameraVertUniformBuffer;
    std::unique_ptr<Buffer> m_CameraFragUniformBuffer;
    std::unique_ptr<Buffer> m_PointLightUniformBuffer;
    std::unique_ptr<DescriptorSet> m_MainGlobalSet;
    std::unique_ptr<DescriptorSet> m_BillboardGlobalSet;
};
