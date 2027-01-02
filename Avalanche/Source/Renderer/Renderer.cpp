#include "Renderer.h"

#include <limits>

#include "Context.h"
#include "Core/Log.h"
#include "ImGuiRenderSystem.h"
#include "ShadowMapRenderSystem.h"
#include "ViewportRenderSystem.h"
#include "Window/Window.h"

Renderer::Renderer() = default;

Renderer::Renderer(Window* window, const vk::Extent2D& viewportExtent)
    : m_Window(window)
{
    m_ImGuiRenderSystem = std::make_unique<ImGuiRenderSystem>(*window);
    m_ShadowMapRenderSystem = std::make_unique<ShadowMapRenderSystem>(4096);
    m_ViewportRenderSystem = std::make_unique<ViewportRenderSystem>(
        window->GetSwapchain()->GetFormat(), viewportExtent, *m_ShadowMapRenderSystem);

    AllocateCommandBuffer();
    CreateFence();
    CreateSemaphores();
}

Renderer::~Renderer()
{
	const auto& device = Context::Instance().GetDevice();
	device.waitIdle();

	LOG_T("Destroying VkSemaphore {}", fmt::ptr((VkSemaphore)m_RenderSemaphore))
	device.destroySemaphore(m_RenderSemaphore);

	LOG_T("Destroying VkSemaphore {}", fmt::ptr((VkSemaphore)m_PresentSemaphore))
	device.destroySemaphore(m_PresentSemaphore);

	LOG_T("Destroying VkFence {}", fmt::ptr((VkFence)m_Fence))
	device.destroyFence(m_Fence);
}

bool Renderer::BeginFrame()
{
    const auto& device = Context::Instance().GetDevice();
    if (device.waitForFences(m_Fence, true, std::numeric_limits<uint64_t>::max()) != vk::Result::eSuccess)
    {
        ASSERT(0, "Failed to wait for fence")
        return false;
    }

    const VkResult result = vkAcquireNextImageKHR(device, m_Window->GetSwapchain()->GetSwapchain(),
        std::numeric_limits<uint64_t>::max(), m_PresentSemaphore, VK_NULL_HANDLE, &m_ImageIndex);
    if (result == VK_ERROR_OUT_OF_DATE_KHR)
    {
        m_Window->RecreateSwapchain(m_ImGuiRenderSystem->GetRenderPass());
        return false;
    }
    if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
    {
        ASSERT(0, "Failed to acquire next swapchain image")
        return false;
    }

    Context::Instance().GetDescriptorArena()->Flip();
    m_CommandBuffer.reset();
    vk::CommandBufferBeginInfo commandBufferBegin;
    commandBufferBegin.setFlags(vk::CommandBufferUsageFlagBits::eOneTimeSubmit);
    m_CommandBuffer.begin(commandBufferBegin);
    return true;
}

void Renderer::Render(const Camera& camera, const Scene& scene)
{
    if (!BeginFrame())
        return;

    const RenderFrameContext frame{m_CommandBuffer, camera, scene, m_ImageIndex};
    m_ShadowMapRenderSystem->Render(frame);

    m_ViewportRenderSystem->Render(frame);
    m_ImGuiRenderSystem->Render(frame);

    EndFrame();
}

void Renderer::OnResize(vk::Extent2D extent) const
{
	m_ViewportRenderSystem->OnResize(extent);
}

void* Renderer::GetViewportTextureID() const
{
	return m_ViewportRenderSystem->GetViewportTextureID();
}

void Renderer::AllocateCommandBuffer()
{
	m_CommandBuffer = Context::Instance().GetCommandManager()->AllocateCommandBuffer();
}

void Renderer::CreateSemaphores()
{
	const auto& device = Context::Instance().GetDevice();
	const vk::SemaphoreCreateInfo semaphoreInfo;
	m_RenderSemaphore = device.createSemaphore(semaphoreInfo);
	LOG_T("VkSemaphore {0} created successfully", fmt::ptr((VkSemaphore)m_RenderSemaphore))
	m_PresentSemaphore = device.createSemaphore(semaphoreInfo);
	LOG_T("VkSemaphore {0} created successfully", fmt::ptr((VkSemaphore)m_PresentSemaphore))
}

void Renderer::CreateFence()
{
	vk::FenceCreateInfo fenceInfo;
	fenceInfo.setFlags(vk::FenceCreateFlagBits::eSignaled);
	m_Fence = Context::Instance().GetDevice().createFence(fenceInfo);
	LOG_T("VkFence {0} created successfully", fmt::ptr((VkFence)m_Fence))
}

void Renderer::EndFrame() const
{
	m_CommandBuffer.end();

	vk::SubmitInfo submit;
	vk::PipelineStageFlags flags = vk::PipelineStageFlagBits::eColorAttachmentOutput;
	submit.setCommandBuffers(m_CommandBuffer)
		.setWaitSemaphores(m_PresentSemaphore)
		.setWaitDstStageMask(flags)
		.setSignalSemaphores(m_RenderSemaphore);

	Context::Instance().GetDevice().resetFences(m_Fence);
	VkResult result = vkQueueSubmit(Context::Instance().GetGraphicsQueue(), 1, (VkSubmitInfo*)&submit, m_Fence);

	if (result != VK_SUCCESS)
	{
		ASSERT(0, "Failed to submit frame")
		return;
	}

	vk::PresentInfoKHR present;
	present.setWaitSemaphores(m_RenderSemaphore)
		.setImageIndices(m_ImageIndex)
		.setSwapchains(m_Window->GetSwapchain()->GetSwapchain());

	result = vkQueuePresentKHR(Context::Instance().GetPresentQueue(), (VkPresentInfoKHR*)&present);

	if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR || m_Window->SwapchainOutdated())
	{
		m_Window->RecreateSwapchain(m_ImGuiRenderSystem->GetRenderPass());
	}
	else if (result != VK_SUCCESS)
	{
		ASSERT(0, "Failed to present image")
	}
}
