#pragma once

#include <memory>
#include <glm/glm.hpp>

#include "RenderSystem.h"
#include "RenderTarget.h"
#include "Vulkan/DescriptorSet.h"
#include "Vulkan/Pipeline.h"

class ShadowMapRenderSystem final : public RenderSystem
{
public:
    explicit ShadowMapRenderSystem(uint32_t resolution);
    ~ShadowMapRenderSystem() override;

    void Render(const RenderFrameContext& frame) override;

    const Texture* GetShadowMap() const { return m_RenderTarget->GetDepthAttachment(); }
    const Buffer* GetLightSpaceUniformBuffer() const { return m_UniformBuffer.get(); }

private:
    void Begin(const RenderFrameContext& frame) const;
    void End(const RenderFrameContext& frame) const;

    struct ShadowMapPushConstant
    {
        glm::mat4 Model{1.0f};
    };

    struct ShadowMapUniformBuffer
    {
        glm::mat4 ViewProjection{1.0f};
    } m_UniformBufferData{};

    std::unique_ptr<RenderTarget> m_RenderTarget;
    std::unique_ptr<Pipeline> m_Pipeline;
    std::unique_ptr<Buffer> m_UniformBuffer;
    std::unique_ptr<DescriptorSet> m_ShadowMapGlobalSet;
    uint32_t m_Resolution;
};
