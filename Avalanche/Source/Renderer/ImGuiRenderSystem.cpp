#include "ImGuiRenderSystem.h"

#include <imgui.h>
#include <vector>

#include "Context.h"
#include "Core/Log.h"
#include "ImmediateContext.h"
#include "ImGui/imgui_impl_glfw.h"
#include "ImGui/imgui_impl_vulkan.h"
#include "Vulkan/RenderPass.h"
#include "Window/Window.h"
#include <Windows.h>

ImGuiRenderSystem::ImGuiRenderSystem(Window& window)
    : m_Window(window)
{
    RenderPassCreateInfo renderPassInfo;
    renderPassInfo.setEnableDepthAttachment(false)
        .setColorAttachmentFormat(m_Window.GetSwapchain()->GetFormat())
        .setLoadOp(vk::AttachmentLoadOp::eClear)
        .setStoreOp(vk::AttachmentStoreOp::eStore)
        .setInitialLayout(vk::ImageLayout::eUndefined)
        .setFinalLayout(vk::ImageLayout::ePresentSrcKHR);
    m_RenderPass = std::make_unique<RenderPass>(renderPassInfo);

    InitImGui();
    const auto extent = m_Window.GetSwapchain()->GetExtent();
    m_Window.GetSwapchain()->CreateFramebuffers(extent.width, extent.height, GetRenderPass());
}

ImGuiRenderSystem::~ImGuiRenderSystem()
{
    const auto& device = Context::Instance().GetDevice();
    device.waitIdle();

    ImGui::SetCurrentContext(m_ImGuiContext);
    ImGui_ImplVulkan_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext(m_ImGuiContext);

    LOG_T("Destroying VkDescriptorPool {}", fmt::ptr((VkDescriptorPool)m_ImGuiPool))
    device.destroyDescriptorPool(m_ImGuiPool);
}

vk::RenderPass ImGuiRenderSystem::GetRenderPass() const
{
    return m_RenderPass->GetRenderPass();
}

void ImGuiRenderSystem::Render(const RenderFrameContext& frame)
{
    Begin(frame);
    if (ImDrawData* drawData = ImGui::GetDrawData())
        ImGui_ImplVulkan_RenderDrawData(drawData, frame.CommandBuffer);
    End(frame);
}

void ImGuiRenderSystem::Begin(const RenderFrameContext& frame) const
{
    // Read the current swapchain target each frame; extent changes do not affect
    // the backend's independent vertex/index-buffer ring.
    const auto* swapchain = m_Window.GetSwapchain();
    vk::Rect2D area;
    area.setOffset({0, 0}).setExtent(swapchain->GetExtent());
    vk::ClearValue color;
    color.setColor({0.1f, 0.1f, 0.1f, 1.0f});
    vk::RenderPassBeginInfo renderPassBegin;
    renderPassBegin.setRenderPass(GetRenderPass())
        .setRenderArea(area)
        .setFramebuffer(swapchain->GetFramebuffer(frame.ImageIndex))
        .setClearValues(color);
    frame.CommandBuffer.beginRenderPass(renderPassBegin, vk::SubpassContents::eInline);
}

void ImGuiRenderSystem::End(const RenderFrameContext& frame) const
{
    frame.CommandBuffer.endRenderPass();
}

void ImGuiRenderSystem::InitImGui()
{
	const auto& ctx = Context::Instance();

	std::vector<vk::DescriptorPoolSize> poolSizes =
	{
		{vk::DescriptorType::eSampler, 1000},
		{vk::DescriptorType::eCombinedImageSampler, 1000},
		{vk::DescriptorType::eSampledImage, 1000},
		{vk::DescriptorType::eStorageImage, 1000},
		{vk::DescriptorType::eUniformTexelBuffer, 1000},
		{vk::DescriptorType::eStorageTexelBuffer, 1000},
		{vk::DescriptorType::eUniformBuffer, 1000},
		{vk::DescriptorType::eStorageBuffer, 1000},
		{vk::DescriptorType::eUniformBufferDynamic, 1000},
		{vk::DescriptorType::eStorageBufferDynamic, 1000},
		{vk::DescriptorType::eInputAttachment, 1000}
	};

	vk::DescriptorPoolCreateInfo poolInfo;
	poolInfo.setFlags(vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet)
		.setMaxSets(1000)
		.setPoolSizes(poolSizes);

	m_ImGuiPool = ctx.GetDevice().createDescriptorPool(poolInfo);
	LOG_T("VkDescriptorPool {} created successfully", fmt::ptr((VkDescriptorPool)m_ImGuiPool))


	// Setup Dear ImGui context
	IMGUI_CHECKVERSION();
	m_ImGuiContext = ImGui::CreateContext();

	ImGuiIO& io = ImGui::GetIO();
	(void)io;
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard; // Enable Keyboard Controls
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad; // Enable Gamepad Controls
	io.ConfigFlags |= ImGuiConfigFlags_DockingEnable; // Enable Docking
	//io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;         // Enable Multi-Viewport / Platform Windows
	//io.ConfigFlags |= ImGuiConfigFlags_ViewportsNoTaskBarIcons;
	//io.ConfigFlags |= ImGuiConfigFlags_ViewportsNoMerge;

	const float DPI_MULTIPLIER = (float)GetDpiForSystem() / 96.f;
	float fontSize = 18.0f * DPI_MULTIPLIER; // *2.0f;
	io.Fonts->AddFontFromFileTTF("Content/SF-Mono-Light.otf", fontSize);
	io.FontDefault = io.Fonts->AddFontFromFileTTF("Content/SF-Mono-Regular.otf", fontSize);

	// Setup Dear ImGui style
	ImGui::StyleColorsDark();
	//ImGui::StyleColorsClassic();

	// When viewports are enabled we tweak WindowRounding/WindowBg so platform windows can look identical to regular ones.
	ImGuiStyle& style = ImGui::GetStyle();
	if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
	{
		style.WindowRounding = 0.0f;
		style.Colors[ImGuiCol_WindowBg].w = 1.0f;
	}

	auto& colors = ImGui::GetStyle().Colors;
	colors[ImGuiCol_WindowBg] = ImVec4{ 0.1f, 0.105f, 0.11f, 1.0f };

	// Headers
	colors[ImGuiCol_Header] = ImVec4{ 0.2f, 0.205f, 0.21f, 1.0f };
	colors[ImGuiCol_HeaderHovered] = ImVec4{ 0.3f, 0.305f, 0.31f, 1.0f };
	colors[ImGuiCol_HeaderActive] = ImVec4{ 0.15f, 0.1505f, 0.151f, 1.0f };

	// Buttons
	colors[ImGuiCol_Button] = ImVec4{ 0.2f, 0.205f, 0.21f, 1.0f };
	colors[ImGuiCol_ButtonHovered] = ImVec4{ 0.3f, 0.305f, 0.31f, 1.0f };
	colors[ImGuiCol_ButtonActive] = ImVec4{ 0.15f, 0.1505f, 0.151f, 1.0f };

	// Frame BG
	colors[ImGuiCol_FrameBg] = ImVec4{ 0.2f, 0.205f, 0.21f, 1.0f };
	colors[ImGuiCol_FrameBgHovered] = ImVec4{ 0.3f, 0.305f, 0.31f, 1.0f };
	colors[ImGuiCol_FrameBgActive] = ImVec4{ 0.15f, 0.1505f, 0.151f, 1.0f };

	// Tabs
	colors[ImGuiCol_Tab] = ImVec4{ 0.15f, 0.1505f, 0.151f, 1.0f };
	colors[ImGuiCol_TabHovered] = ImVec4{ 0.38f, 0.3805f, 0.381f, 1.0f };
	colors[ImGuiCol_TabActive] = ImVec4{ 0.28f, 0.2805f, 0.281f, 1.0f };
	colors[ImGuiCol_TabUnfocused] = ImVec4{ 0.15f, 0.1505f, 0.151f, 1.0f };
	colors[ImGuiCol_TabUnfocusedActive] = ImVec4{ 0.2f, 0.205f, 0.21f, 1.0f };

	// Title
	colors[ImGuiCol_TitleBg] = ImVec4{ 0.15f, 0.1505f, 0.151f, 1.0f };
	colors[ImGuiCol_TitleBgActive] = ImVec4{ 0.15f, 0.1505f, 0.151f, 1.0f };
	colors[ImGuiCol_TitleBgCollapsed] = ImVec4{ 0.15f, 0.1505f, 0.151f, 1.0f };

	ImGui_ImplGlfw_InitForVulkan(m_Window.GetGLFWWindow(), true);

	ImGui_ImplVulkan_InitInfo imguiInfo{};
	imguiInfo.Instance = ctx.GetInstance();
	imguiInfo.Device = ctx.GetDevice();
	imguiInfo.PhysicalDevice = ctx.GetPhysicalDevice();
	imguiInfo.Queue = ctx.GetGraphicsQueue();
	imguiInfo.DescriptorPool = m_ImGuiPool;
	imguiInfo.MinImageCount = m_Window.GetSwapchain()->GetImageCount();
	imguiInfo.ImageCount = m_Window.GetSwapchain()->GetImageCount();
	imguiInfo.MSAASamples = VK_SAMPLE_COUNT_1_BIT;

	ImGui_ImplVulkan_Init(&imguiInfo, m_RenderPass->GetRenderPass());

	ImmediateContext::Instance().Submit([&](vk::CommandBuffer commandBuffer)
		{
			ImGui_ImplVulkan_CreateFontsTexture(commandBuffer);
		});

	ImGui_ImplVulkan_DestroyFontUploadObjects();
}
