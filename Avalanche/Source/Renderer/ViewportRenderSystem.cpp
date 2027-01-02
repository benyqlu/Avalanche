#include "ViewportRenderSystem.h"

#include <iterator>

#include "Context.h"
#include "RenderTarget.h"
#include "ShadowMapRenderSystem.h"
#include "Scene/Scene.h"
#include "Scene/Components/Components.h"
#include "Vulkan/DescriptorSet.h"
#include "Vulkan/Pipeline.h"

ViewportRenderSystem::ViewportRenderSystem(vk::Format colorFormat, vk::Extent2D extent,
    const ShadowMapRenderSystem& shadowSystem)
{
    RenderTargetCreateInfo renderTargetInfo;
    renderTargetInfo.setColorFormat(colorFormat)
        .setExtent(extent)
        .setRenderColor(true)
        .setRenderDepth(true)
        .setImGuiReadable(true);
    m_RenderTarget = std::make_unique<RenderTarget>(renderTargetInfo);

    PipelineCreateInfo mainPipelineInfo{};
    mainPipelineInfo.setVertexShader("Shaders/Phong.vert.hlsl.spv")
        .setFragmentShader("Shaders/Phong.frag.hlsl.spv")
        .setRenderPass(m_RenderTarget->GetRenderPass())
        .setCullMode(vk::CullModeFlagBits::eBack)
        .setPushConstantSize(sizeof(MainPushConstant))
        .setVertexInputInfo(ModelVertex::Layout().GetVertexInputInfo());
    m_MainPipeline = std::make_unique<Pipeline>(mainPipelineInfo);

    PipelineCreateInfo billboardPipelineInfo{};
    billboardPipelineInfo.setVertexShader("Shaders/Billboard.vert.hlsl.spv")
        .setFragmentShader("Shaders/Billboard.frag.hlsl.spv")
        .setRenderPass(m_RenderTarget->GetRenderPass())
        .setCullMode(vk::CullModeFlagBits::eNone)
        .setPushConstantSize(sizeof(BillboardPushConstant))
        .setVertexInputInfo(Billboard::Layout().GetVertexInputInfo());
    m_BillboardPipeline = std::make_unique<Pipeline>(billboardPipelineInfo);

    m_CameraVertUniformBuffer = std::make_unique<Buffer>(
        vk::BufferUsageFlagBits::eUniformBuffer, VMA_MEMORY_USAGE_CPU_TO_GPU, sizeof(CameraDataVert));
    m_CameraFragUniformBuffer = std::make_unique<Buffer>(
        vk::BufferUsageFlagBits::eUniformBuffer, VMA_MEMORY_USAGE_CPU_TO_GPU, sizeof(CameraDataFrag));
    m_PointLightUniformBuffer = std::make_unique<Buffer>(
        vk::BufferUsageFlagBits::eUniformBuffer, VMA_MEMORY_USAGE_CPU_TO_GPU, sizeof(PointLightData));

    const auto* mainLayout = m_MainPipeline->GetShader()->GetShaderResourceLayout();
    m_MainGlobalSet = std::make_unique<DescriptorSet>(mainLayout->GetLayout(Context::GLOBAL_SET));
    m_MainGlobalSet->SetUniformBuffer(0, m_CameraVertUniformBuffer.get());
    m_MainGlobalSet->SetUniformBuffer(1, m_PointLightUniformBuffer.get());
    m_MainGlobalSet->SetUniformBuffer(2, m_CameraFragUniformBuffer.get());
    m_MainGlobalSet->SetUniformBuffer(3, shadowSystem.GetLightSpaceUniformBuffer());
    m_MainGlobalSet->SetSampledImage(4, shadowSystem.GetShadowMap());
    m_MainGlobalSet->SetSampler(5, Context::Instance().GetSamplers().ShadowPCF.get());
    m_MainGlobalSet->WriteAndClear();

    const auto* billboardLayout = m_BillboardPipeline->GetShader()->GetShaderResourceLayout();
    m_BillboardGlobalSet = std::make_unique<DescriptorSet>(billboardLayout->GetLayout(Context::GLOBAL_SET));
    m_BillboardGlobalSet->SetUniformBuffer(0, m_CameraVertUniformBuffer.get());
    m_BillboardGlobalSet->WriteAndClear();

    Context::Instance().SetMaterialDescriptorSetLayout(mainLayout->GetLayout(Context::PER_MATERIAL_SET));
    Context::Instance().SetBillboardDescriptorSetLayout(billboardLayout->GetLayout(Context::PER_MATERIAL_SET));
}

ViewportRenderSystem::~ViewportRenderSystem() = default;

void ViewportRenderSystem::Render(const RenderFrameContext& frame)
{
    UpdateUniforms(frame);
    Begin(frame);
    DrawMeshes(frame);
    DrawBillboards(frame);
    End(frame);
}

void ViewportRenderSystem::Begin(const RenderFrameContext& frame) const
{
    m_RenderTarget->Begin(frame.CommandBuffer);
    const auto extent = m_RenderTarget->GetExtent();
    vk::Viewport viewport;
    viewport.setX(0.f)
        .setY(static_cast<float>(extent.height))
        .setWidth(static_cast<float>(extent.width))
        .setHeight(-static_cast<float>(extent.height))
        .setMinDepth(0.f)
        .setMaxDepth(1.f);
    vk::Rect2D scissor;
    scissor.setOffset({0, 0}).setExtent(extent);
    frame.CommandBuffer.setViewport(0, viewport);
    frame.CommandBuffer.setScissor(0, scissor);
}

void ViewportRenderSystem::End(const RenderFrameContext& frame) const
{
    m_RenderTarget->End(frame.CommandBuffer);
}

void ViewportRenderSystem::UpdateUniforms(const RenderFrameContext& frame)
{
    // Both pipelines consume the same camera layout and share this buffer.
    const CameraDataVert cameraVert{
        frame.ViewCamera.GetProjection(), frame.ViewCamera.GetView(), frame.ViewCamera.GetViewProjection()};
    m_CameraVertUniformBuffer->SetData(&cameraVert);
    const CameraDataFrag cameraFrag{frame.ViewCamera.GetPosition()};
    m_CameraFragUniformBuffer->SetData(&cameraFrag);

    PointLightData pointLights{};
    const auto lightView = frame.SceneData.GetAllEntitiesWith<const PointLightComponent, const TransformComponent>();
    for (const auto entity : lightView)
    {
        if (pointLights.Count == std::size(pointLights.Lights))
            break;

        const auto& [light, transform] = lightView.get<const PointLightComponent, const TransformComponent>(entity);
        auto& data = pointLights.Lights[pointLights.Count++];
        data.Position = transform.Translation;
        data.Color = light.Color;
    }
    m_PointLightUniformBuffer->SetData(&pointLights);
}

void ViewportRenderSystem::DrawMeshes(const RenderFrameContext& frame) const
{
    const auto commandBuffer = frame.CommandBuffer;
    m_MainPipeline->Bind(commandBuffer);
    m_MainGlobalSet->Bind(commandBuffer, m_MainPipeline->GetLayout(), Context::GLOBAL_SET);

    const auto meshView = frame.SceneData.GetAllEntitiesWith<const TransformComponent, const StaticMeshComponent>();
    for (const auto entity : meshView)
    {
        const auto& [transform, mesh] = meshView.get<const TransformComponent, const StaticMeshComponent>(entity);
        if (!mesh.Visible || !mesh.StaticMesh)
            continue;

        MainPushConstant pushConstant;
        pushConstant.Model = transform.GetModelMat();
        pushConstant.NormalMat = glm::transpose(glm::inverse(pushConstant.Model));
        commandBuffer.pushConstants(m_MainPipeline->GetLayout(), vk::ShaderStageFlagBits::eVertex, 0,
            sizeof(MainPushConstant), &pushConstant);

        mesh.StaticMesh->Bind(commandBuffer);
        mesh.StaticMesh->GetMaterial()->Bind(commandBuffer);
        mesh.StaticMesh->Draw(commandBuffer);
    }
}

void ViewportRenderSystem::DrawBillboards(const RenderFrameContext& frame) const
{
    const auto commandBuffer = frame.CommandBuffer;
    m_BillboardPipeline->Bind(commandBuffer);
    m_BillboardGlobalSet->Bind(commandBuffer, m_BillboardPipeline->GetLayout(), Context::GLOBAL_SET);

    const auto view = frame.SceneData.GetAllEntitiesWith<const TransformComponent, const BillboardComponent>();
    for (const auto entity : view)
    {
        const auto& [transform, billboard] = view.get<const TransformComponent, const BillboardComponent>(entity);
        if (!billboard.BillboardObject)
            continue;

        const BillboardPushConstant pushConstant{transform.Translation};
        commandBuffer.pushConstants(m_BillboardPipeline->GetLayout(), vk::ShaderStageFlagBits::eVertex,
            0, sizeof(BillboardPushConstant), &pushConstant);

        billboard.BillboardObject->Bind(commandBuffer);
        billboard.BillboardObject->Draw(commandBuffer);
    }
}

void ViewportRenderSystem::OnResize(vk::Extent2D extent)
{
    m_RenderTarget->Resize(extent);
}

void* ViewportRenderSystem::GetViewportTextureID() const
{
    return m_RenderTarget->GetColorAttachment()->GetTextureID();
}
