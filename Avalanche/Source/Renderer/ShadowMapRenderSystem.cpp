#include "ShadowMapRenderSystem.h"

#include "Context.h"
#include "Scene/Scene.h"
#include "Scene/Components/Components.h"
#include "Scene/Components/Mesh.h"

ShadowMapRenderSystem::ShadowMapRenderSystem(uint32_t resolution)
    : m_Resolution(resolution)
{
    RenderTargetCreateInfo renderTargetInfo;
    renderTargetInfo.setRenderColor(false)
                    .setRenderDepth(true)
                    .setExtent({resolution, resolution})
                    .setImGuiReadable(false)
                    .setColorFormat(vk::Format::eUndefined);

    m_RenderTarget = std::make_unique<RenderTarget>(renderTargetInfo);

    PipelineCreateInfo pipelineInfo{};
    pipelineInfo.setPushConstantSize(sizeof(ShadowMapPushConstant))
                .setVertexInputInfo(ModelVertex::Layout().GetVertexInputInfo())
                .setCullMode(vk::CullModeFlagBits::eBack)
                .setRenderPass(m_RenderTarget->GetRenderPass())
                .setVertexShader("Shaders/ShadowMap.vert.hlsl.spv")
                .setFragmentShader("")
                .setDepthOnly(true)
                .setDepthBias(true);

    m_Pipeline = std::make_unique<Pipeline>(pipelineInfo);

    m_UniformBuffer = std::make_unique<Buffer>(
        vk::BufferUsageFlagBits::eUniformBuffer, VMA_MEMORY_USAGE_CPU_TO_GPU, sizeof(ShadowMapUniformBuffer));
    m_UniformBuffer->SetData(&m_UniformBufferData);
    m_ShadowMapGlobalSet = std::make_unique<DescriptorSet>(
        m_Pipeline->GetShader()->GetShaderResourceLayout()->GetLayout(Context::GLOBAL_SET));
    m_ShadowMapGlobalSet->SetUniformBuffer(0, m_UniformBuffer.get());
    m_ShadowMapGlobalSet->WriteAndClear();
}

ShadowMapRenderSystem::~ShadowMapRenderSystem() = default;

void ShadowMapRenderSystem::Render(const RenderFrameContext& frame)
{
    const auto commandBuffer = frame.CommandBuffer;
    const auto lightView = frame.SceneData.GetAllEntitiesWith<const TransformComponent, const DirectionalLightComponent>();
    const bool hasLight = lightView.begin() != lightView.end();
    bool castShadows = false;

    m_UniformBufferData.ViewProjection = glm::mat4(1.0f);
    if (hasLight)
    {
        const auto [lightTransform, light] = lightView.get<const TransformComponent, const DirectionalLightComponent>(lightView.front());
        m_UniformBufferData.ViewProjection = light.CalcLightSpaceMatrix(lightTransform.Translation);
        castShadows = light.CastShadows;
    }
    m_UniformBuffer->SetData(&m_UniformBufferData);

    // Clear even without a light so the main pass always samples valid, unshadowed depth.
    Begin(frame);
    if (hasLight && castShadows)
    {
        const auto meshView = frame.SceneData.GetAllEntitiesWith<const TransformComponent, const StaticMeshComponent>();
        for (const auto entity : meshView)
        {
            const auto [transform, mesh] = meshView.get<const TransformComponent, const StaticMeshComponent>(entity);
            if (mesh.Visible && mesh.StaticMesh)
            {
                const ShadowMapPushConstant pushConstant{transform.GetModelMat()};
                commandBuffer.pushConstants(m_Pipeline->GetLayout(), vk::ShaderStageFlagBits::eVertex, 0,
                    sizeof(ShadowMapPushConstant), &pushConstant);

                mesh.StaticMesh->Bind(commandBuffer);
                mesh.StaticMesh->Draw(commandBuffer);
            }
        }
    }
    End(frame);
}

void ShadowMapRenderSystem::Begin(const RenderFrameContext& frame) const
{
    const auto commandBuffer = frame.CommandBuffer;
    m_RenderTarget->Begin(commandBuffer);
    m_Pipeline->Bind(commandBuffer);
    m_ShadowMapGlobalSet->Bind(commandBuffer, m_Pipeline->GetLayout(), Context::GLOBAL_SET);

    vk::Viewport viewport;
    viewport.setX(0.f)
        .setY(static_cast<float>(m_Resolution))
        .setWidth(static_cast<float>(m_Resolution))
        .setHeight(-static_cast<float>(m_Resolution))
        .setMinDepth(0.f)
        .setMaxDepth(1.f);
    vk::Rect2D scissor;
    scissor.setOffset({0, 0}).setExtent({m_Resolution, m_Resolution});
    commandBuffer.setViewport(0, viewport);
    commandBuffer.setScissor(0, scissor);
    commandBuffer.setDepthBias(1.5f, 0.0f, 2.0f);
}

void ShadowMapRenderSystem::End(const RenderFrameContext& frame) const
{
    const auto commandBuffer = frame.CommandBuffer;
    m_RenderTarget->End(commandBuffer);

    vk::ImageMemoryBarrier barrier;
    barrier.setSrcAccessMask(vk::AccessFlagBits::eDepthStencilAttachmentWrite)
            .setDstAccessMask(vk::AccessFlagBits::eShaderRead)
            .setOldLayout(vk::ImageLayout::eDepthStencilAttachmentOptimal)
            .setNewLayout(vk::ImageLayout::eShaderReadOnlyOptimal)
            .setSrcQueueFamilyIndex(VK_QUEUE_FAMILY_IGNORED)
            .setDstQueueFamilyIndex(VK_QUEUE_FAMILY_IGNORED)
            .setImage(m_RenderTarget->GetDepthAttachment()->GetImage())
            .setSubresourceRange({vk::ImageAspectFlagBits::eDepth, 0, 1, 0, 1});

    commandBuffer.pipelineBarrier(
        vk::PipelineStageFlagBits::eEarlyFragmentTests | vk::PipelineStageFlagBits::eLateFragmentTests,
        vk::PipelineStageFlagBits::eFragmentShader, {}, nullptr, nullptr, barrier);
}
