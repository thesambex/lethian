#include <Lethian/Core/Platform/Display.hpp>
#include <Lethian/Core/Engine/EngineFramework.hpp>
#include <Lethian/Core/Filesystem/VirtualFileSystem.hpp>
#include <Lethian/Core/Utils/Logger.hpp>
#include <Lethian/Core/Defines.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <span>
#include <vector>

#include <vulkan/vk_enum_string_helper.h>

#include "Device.hpp"
#include "Swapchain.hpp"
#include "CommandBuffer.hpp"
#include "Pipeline.hpp"
#include "Buffer.hpp"
#include "SpriteRenderer.hpp"
#include "ViewportTarget.hpp"
#include "RHIDriver.hpp"

namespace leth
{
	const std::vector requiredValidationLayers = {"VK_LAYER_KHRONOS_validation"};

	struct Vertex
	{
		std::array<float, 3> position;
		std::array<float, 4> color;
	};

	constexpr std::array TriangleVertices = {Vertex{.position = {0.f, -0.5f, 0.f}, .color = {1.f, 0.f, 0.f, 1.f}},
											 Vertex{.position = {0.5f, 0.5f, 0.f}, .color = {0.f, 1.f, 0.f, 1.f}},
											 Vertex{.position = {-0.5f, 0.5f, 0.f}, .color = {0.f, 0.f, 1.f, 1.f}}};

	constexpr std::array VertexBindings = {VkVertexInputBindingDescription{
		.binding = 0, .stride = sizeof(Vertex), .inputRate = VK_VERTEX_INPUT_RATE_VERTEX}};

	constexpr std::array VertexAttributes = {
		VkVertexInputAttributeDescription{
			.location = 0, .binding = 0, .format = VK_FORMAT_R32G32B32_SFLOAT, .offset = offsetof(Vertex, position)},
		VkVertexInputAttributeDescription{
			.location = 1, .binding = 0, .format = VK_FORMAT_R32G32B32A32_SFLOAT, .offset = offsetof(Vertex, color)}};

	struct ImageState
	{
		VkPipelineStageFlags2 stage;
		VkAccessFlags2 access;
		VkImageLayout layout;
	};

	constexpr ImageState UndefinedState{.stage = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
										.access = VK_ACCESS_2_NONE,
										.layout = VK_IMAGE_LAYOUT_UNDEFINED};

	constexpr ImageState ColorAttachmentState{.stage = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
											  .access = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT |
														VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT,
											  .layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};

	constexpr ImageState PresentState{.stage = VK_PIPELINE_STAGE_2_NONE,
									  .access = VK_ACCESS_2_NONE,
									  .layout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR};

	static void TransitionImage(VkCommandBuffer cmds, VkImage image, const ImageState &from, const ImageState &to)
	{
		const VkImageMemoryBarrier2 barrier{.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
											.srcStageMask = from.stage,
											.srcAccessMask = from.access,
											.dstStageMask = to.stage,
											.dstAccessMask = to.access,
											.oldLayout = from.layout,
											.newLayout = to.layout,
											.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
											.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
											.image = image,
											.subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
																 .baseMipLevel = 0,
																 .levelCount = 1,
																 .baseArrayLayer = 0,
																 .layerCount = 1}};

		const VkDependencyInfo dependencyInfo{.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
											  .imageMemoryBarrierCount = 1,
											  .pImageMemoryBarriers = &barrier};

		vkCmdPipelineBarrier2(cmds, &dependencyInfo);
	}

	static void BeginColorPass(VkCommandBuffer cmds, VkImageView view, const VkExtent2D &extent,
							   const VkClearColorValue &color)
	{
		const VkRenderingAttachmentInfo colorAttachment{.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
														.imageView = view,
														.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
														.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
														.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
														.clearValue = {.color = color}};

		const VkRenderingInfo renderingInfo{.sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
											.renderArea = {.offset = {0, 0}, .extent = extent},
											.layerCount = 1,
											.colorAttachmentCount = 1,
											.pColorAttachments = &colorAttachment};

		vkCmdBeginRendering(cmds, &renderingInfo);
	}

	VkRHIDriver::VkRHIDriver(ADisplay *display, const VirtualFileSystem &vfs, VkRHIMode mode,
							 const GraphicsConfig &config)
		: ARHIDriver(display), m_Vfs(vfs), m_Mode(mode), m_Config(config)
	{
	}

	VkRHIDriver::~VkRHIDriver()
	{
		if (m_CmdBuffer)
		{
			delete m_CmdBuffer;
			m_CmdBuffer = nullptr;
		}

		if (m_SpriteRenderer)
		{
			delete m_SpriteRenderer;
			m_SpriteRenderer = nullptr;
		}

		if (m_VertexBuffer)
		{
			delete m_VertexBuffer;
			m_VertexBuffer = nullptr;
		}

		DestroyTrianglePipelines();

#if ENV_EDITOR
		if (m_ViewportTarget)
		{
			delete m_ViewportTarget;
			m_ViewportTarget = nullptr;
		}
#endif // ENV_EDITOR

		if (m_SwapchainCtx)
		{
			delete m_SwapchainCtx;
			m_SwapchainCtx = nullptr;
		}

		if (m_DeviceCtx)
		{
			delete m_DeviceCtx;
			m_DeviceCtx = nullptr;
		}

		if (m_Surface != VK_NULL_HANDLE && m_Instance != VK_NULL_HANDLE)
		{
			vkDestroySurfaceKHR(m_Instance, m_Surface, nullptr);
			m_Surface = VK_NULL_HANDLE;
		}

		if (m_Instance != VK_NULL_HANDLE)
		{
#ifndef NDEBUG
			if (m_DebugMessenger != VK_NULL_HANDLE)
			{
				const auto destroyFn = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
					vkGetInstanceProcAddr(m_Instance, "vkDestroyDebugUtilsMessengerEXT"));
				if (destroyFn)
					destroyFn(m_Instance, m_DebugMessenger, nullptr);
				m_DebugMessenger = VK_NULL_HANDLE;
			}
#endif

			vkDestroyInstance(m_Instance, nullptr);

			m_Instance = VK_NULL_HANDLE;
			m_IsValidationLayersEnabled = false;
		}
	}

	bool VkRHIDriver::Initialize()
	{
		if (!CreateCtx())
			return false;

		m_DeviceCtx = new VkDeviceCtx(m_Instance);
		if (!m_DeviceCtx->Create(m_Surface))
			return false;

		const SwapchainDesc swapchainDesc{
			.width = static_cast<std::uint32_t>(display->GetWidth()),
			.height = static_cast<std::uint32_t>(display->GetHeight()),
			.imageCount = m_Config.imageCount,
			.isVsyncEnabled = m_Config.isVsyncEnabled,
			.isSrgb = m_Mode == VkRHIMode::Game,
		};

		m_SwapchainCtx = new VkSwapchainCtx(m_DeviceCtx, m_Surface);
		if (!m_SwapchainCtx->Create(swapchainDesc))
			return false;

		m_CmdBuffer = new VkCmdBufferCtx(m_DeviceCtx);
		if (!m_CmdBuffer->Create())
			return false;

#if ENV_EDITOR
		m_ViewportTarget = new VkViewportTarget(m_DeviceCtx);
#endif // ENV_EDITOR

		return CreateSceneResources();
	}

	bool VkRHIDriver::CreateSceneResources()
	{
		const std::array spriteFormats = {
			m_SwapchainCtx->GetFormat(),
#if ENV_EDITOR
			VkViewportTarget::ColorFormat,
#endif // ENV_EDITOR
		};

		m_SpriteRenderer = new VkSpriteRenderer(m_DeviceCtx);
		if (!m_SpriteRenderer->Create(spriteFormats))
			return false;

		m_VertexBuffer = new VkBufferCtx(m_DeviceCtx);
		if (!m_VertexBuffer->Create(std::as_bytes(std::span(TriangleVertices)), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT))
			return false;

		return CreateTrianglePipelines();
	}

	bool VkRHIDriver::CreateTrianglePipelines()
	{
		constexpr std::string_view vertexPath = "shaders/vertex.vert.spv";
		constexpr std::string_view fragmentPath = "shaders/pixel.frag.spv";
		if (!m_Vfs.Exists(vertexPath) || !m_Vfs.Exists(fragmentPath))
		{
			LETH_CORE_WARN("[Vulkan] The project has no triangle shaders, skipping.");
			return true;
		}

		const auto vertexShader = m_Vfs.Read(vertexPath);
		const auto fragmentShader = m_Vfs.Read(fragmentPath);
		if (!vertexShader || !fragmentShader)
			return false;

		VkPipelineDesc pipelineDesc{.vertexShader = vertexShader->GetData(),
									.fragmentShader = fragmentShader->GetData(),
									.colorFormat = m_SwapchainCtx->GetFormat(),
									.bindings = VertexBindings,
									.attributes = VertexAttributes};

		m_Pipeline = new VkPipelineCtx(m_DeviceCtx);
		if (!m_Pipeline->Create(pipelineDesc))
			return false;

#if ENV_EDITOR
		pipelineDesc.colorFormat = VkViewportTarget::ColorFormat;

		m_ViewportPipeline = new VkPipelineCtx(m_DeviceCtx);
		if (!m_ViewportPipeline->Create(pipelineDesc))
			return false;
#endif // ENV_EDITOR

		return true;
	}

	void VkRHIDriver::DestroyTrianglePipelines()
	{
		delete m_Pipeline;
		m_Pipeline = nullptr;

#if ENV_EDITOR
		delete m_ViewportPipeline;
		m_ViewportPipeline = nullptr;
#endif // ENV_EDITOR
	}

	Vector2 VkRHIDriver::GetRenderSize() const
	{
		if (!m_SwapchainCtx)
			return {0.f, 0.f};

		VkExtent2D extent = m_SwapchainCtx->GetExtent();

#if ENV_EDITOR
		if (m_OverlayCallback)
			extent = m_ViewportTarget->GetExtent();
#endif // ENV_EDITOR

		return {static_cast<float>(extent.width), static_cast<float>(extent.height)};
	}

	TextureHandle VkRHIDriver::CreateTexture(const TextureData &texture)
	{
		return m_SpriteRenderer ? m_SpriteRenderer->CreateTexture(texture) : TextureHandle::Invalid;
	}

	void VkRHIDriver::DestroyTexture(TextureHandle texture)
	{
		if (m_SpriteRenderer)
			m_SpriteRenderer->DestroyTexture(texture);
	}

	void VkRHIDriver::SubmitSprites(const Camera2D &camera, std::span<const SpriteInstance> sprites,
									std::span<const SpriteBatch> batches)
	{
		if (m_SpriteRenderer)
			m_SpriteRenderer->Submit(camera, sprites, batches);
	}

	bool VkRHIDriver::RenderFrame()
	{
		const bool isRendered = DrawFrame();
		m_SpriteRenderer->Clear();
		return isRendered;
	}

	bool VkRHIDriver::DrawFrame()
	{
		if (!m_SwapchainCtx->IsDrawable())
			return true;

		if (m_IsSwapchainDirty)
		{
			if (!m_SwapchainCtx->Recreate())
				return false;

			m_IsSwapchainDirty = false;
		}

		if (!m_CmdBuffer->WaitForFrame())
			return false;

		const VkSemaphore imageAvailable = m_CmdBuffer->GetCurrentFrame().imageAvailable;

		VkResult acquireResult = m_SwapchainCtx->AcquireNextImage(imageAvailable);
		if (acquireResult == VK_ERROR_OUT_OF_DATE_KHR)
		{
			if (!m_SwapchainCtx->Recreate())
				return false;

			acquireResult = m_SwapchainCtx->AcquireNextImage(imageAvailable);
		}

		if (acquireResult == VK_ERROR_OUT_OF_DATE_KHR)
		{
			m_IsSwapchainDirty = true;
			return true;
		}

		if (acquireResult != VK_SUCCESS && acquireResult != VK_SUBOPTIMAL_KHR)
		{
			LETH_CORE_CRITICAL("[Vulkan] Failed to acquire swapchain image: {}", string_VkResult(acquireResult));
			return false;
		}

		if (!m_SpriteRenderer->Upload(m_CmdBuffer->GetFrameIndex()))
			return false;

		m_CmdBuffer->Begin();

		constexpr VkClearColorValue clearColor{.float32 = {0.02f, 0.02f, 0.02f, 1.f}};

#if ENV_EDITOR
		if (m_OverlayCallback)
		{
			RecordViewport(clearColor);
			RecordOverlay();
		}
		else
#endif // ENV_EDITOR
			RecordScene(clearColor);

		m_CmdBuffer->End();

		if (!m_CmdBuffer->Submit(m_SwapchainCtx->GetImage(m_SwapchainCtx->GetCurrentImageIndex()).renderFinished))
			return false;

		const VkResult presentResult = m_SwapchainCtx->Present();
		if (presentResult == VK_ERROR_OUT_OF_DATE_KHR || presentResult == VK_SUBOPTIMAL_KHR ||
			acquireResult == VK_SUBOPTIMAL_KHR)
		{
			m_IsSwapchainDirty = true;
			return true;
		}

		if (presentResult != VK_SUCCESS)
		{
			LETH_CORE_CRITICAL("[Vulkan] Failed to present swapchain image: {}", string_VkResult(presentResult));
			return false;
		}

		return true;
	}

	void VkRHIDriver::DrawScene(VkCommandBuffer cmds, const VkPipelineCtx *pipeline, VkFormat format,
								const VkExtent2D &extent)
	{
		if (!m_SpriteRenderer->IsEmpty())
			m_SpriteRenderer->Draw(cmds, format, extent);
		else if (pipeline)
			DrawTriangle(cmds, *pipeline, extent);
	}

	void VkRHIDriver::DrawTriangle(VkCommandBuffer cmds, const VkPipelineCtx &pipeline, const VkExtent2D &extent)
	{
		const VkBuffer vertexBuffer = m_VertexBuffer->GetBuffer();
		constexpr VkDeviceSize offset = 0;

		pipeline.Bind(cmds, {.extent = extent});
		vkCmdBindVertexBuffers(cmds, 0, 1, &vertexBuffer, &offset);
		vkCmdDraw(cmds, static_cast<std::uint32_t>(TriangleVertices.size()), 1, 0, 0);
	}

	void VkRHIDriver::RecordScene(const VkClearColorValue &color)
	{
		const VkCommandBuffer cmds = m_CmdBuffer->GetCurrentFrame().cmds;
		const auto &image = m_SwapchainCtx->GetImage(m_SwapchainCtx->GetCurrentImageIndex());

		TransitionImage(cmds, image.image, UndefinedState, ColorAttachmentState);
		BeginColorPass(cmds, image.imageView, m_SwapchainCtx->GetExtent(), color);
		DrawScene(cmds, m_Pipeline, m_SwapchainCtx->GetFormat(), m_SwapchainCtx->GetExtent());
		vkCmdEndRendering(cmds);
		TransitionImage(cmds, image.image, ColorAttachmentState, PresentState);
	}

#if ENV_EDITOR
	void VkRHIDriver::RecordViewport(const VkClearColorValue &color)
	{
		if (!m_ViewportTarget->IsValid())
			return;

		const VkCommandBuffer cmds = m_CmdBuffer->GetCurrentFrame().cmds;

		constexpr ImageState discardedState{.stage = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
											.access = VK_ACCESS_2_NONE,
											.layout = VK_IMAGE_LAYOUT_UNDEFINED};

		constexpr ImageState sampledState{.stage = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
										  .access = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
										  .layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};

		TransitionImage(cmds, m_ViewportTarget->GetImage(), discardedState, ColorAttachmentState);
		BeginColorPass(cmds, m_ViewportTarget->GetColorView(), m_ViewportTarget->GetExtent(), color);
		DrawScene(cmds, m_ViewportPipeline, VkViewportTarget::ColorFormat, m_ViewportTarget->GetExtent());
		vkCmdEndRendering(cmds);
		TransitionImage(cmds, m_ViewportTarget->GetImage(), ColorAttachmentState, sampledState);
	}

	void VkRHIDriver::RecordOverlay()
	{
		const VkCommandBuffer cmds = m_CmdBuffer->GetCurrentFrame().cmds;
		const auto &image = m_SwapchainCtx->GetImage(m_SwapchainCtx->GetCurrentImageIndex());

		TransitionImage(cmds, image.image, UndefinedState, ColorAttachmentState);
		BeginColorPass(cmds, image.imageView, m_SwapchainCtx->GetExtent(), {.float32 = {0.f, 0.f, 0.f, 1.f}});
		m_OverlayCallback(cmds);
		vkCmdEndRendering(cmds);
		TransitionImage(cmds, image.image, ColorAttachmentState, PresentState);
	}

	VkEditorContext VkRHIDriver::GetEditorContext() const
	{
		return {.instance = m_Instance,
				.physicalDevice = m_DeviceCtx->GetPhysicalDevice(),
				.device = m_DeviceCtx->GetLogicalDevice(),
				.graphicsQueue = m_DeviceCtx->GetQueues().graphics,
				.graphicsFamily = m_DeviceCtx->GetQueueFamilies().graphicsFamily.value(),
				.imageCount = std::max(m_SwapchainCtx->GetImageCount(), static_cast<std::uint32_t>(MaxFramesInFlight)),
				.colorFormat = m_SwapchainCtx->GetFormat()};
	}

	bool VkRHIDriver::ResizeViewport(std::uint32_t width, std::uint32_t height)
	{
		return m_ViewportTarget->Resize({.width = width, .height = height});
	}

	VkImageView VkRHIDriver::GetTextureView(TextureHandle texture) const
	{
		return m_SpriteRenderer->GetTextureView(texture);
	}

	bool VkRHIDriver::ReloadShaders()
	{
		vkDeviceWaitIdle(m_DeviceCtx->GetLogicalDevice());
		DestroyTrianglePipelines();

		if (CreateTrianglePipelines())
			return true;

		DestroyTrianglePipelines();
		return false;
	}

	VkImageView VkRHIDriver::GetViewportImageView() const
	{
		return m_ViewportTarget->GetSampledView();
	}
#endif // ENV_EDITOR

#ifndef NDEBUG
	static VKAPI_ATTR VkBool32 VKAPI_CALL DebugCallback(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
														VkDebugUtilsMessageTypeFlagsEXT type,
														const VkDebugUtilsMessengerCallbackDataEXT *callbackData,
														void *userData)
	{
		switch (severity)
		{
		case VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT:
			LETH_CORE_TRACE("[Vulkan] {}", callbackData->pMessage);
			break;
		case VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT:
			LETH_CORE_INFO("[Vulkan] {}", callbackData->pMessage);
			break;
		case VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT:
			LETH_CORE_WARN("[Vulkan] {}", callbackData->pMessage);
			break;
		case VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT:
			LETH_CORE_ERROR("[Vulkan] {}", callbackData->pMessage);
			break;
		default:
			break;
		}
		return VK_FALSE;
	}

	static VkDebugUtilsMessengerCreateInfoEXT MakeDebugMessengerCreateInfo()
	{
		return VkDebugUtilsMessengerCreateInfoEXT{
			.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
			.messageSeverity =
				VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT |
				VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
			.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
						   VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
						   VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,
			.pfnUserCallback = DebugCallback,
		};
	}
#endif

	bool VkRHIDriver::CreateCtx()
	{
		std::vector extensions{VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_GET_SURFACE_CAPABILITIES_2_EXTENSION_NAME};

#ifdef _WIN32
		extensions.push_back(VK_KHR_WIN32_SURFACE_EXTENSION_NAME);
#endif // _WIN32

		const auto &engineInfo = GameMetaCtx::Get().meta;

		const VkApplicationInfo appInfo{
			.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
			.pApplicationName = engineInfo.name.data(),
			.applicationVersion =
				VK_MAKE_API_VERSION(0, engineInfo.majorVersion, engineInfo.minorVersion, engineInfo.versionPatch),
			.pEngineName = "Lethian",
			.engineVersion = VK_MAKE_API_VERSION(0, LETH_VERSION_MAJOR, LETH_VERSION_MINOR, LETH_VERSION_PATCH),
			.apiVersion = MaxApiVersion};

		VkInstanceCreateInfo createInfo = {
			.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
			.pNext = nullptr,
			.pApplicationInfo = &appInfo,
			.enabledLayerCount = 0,
			.ppEnabledLayerNames = nullptr,
			.enabledExtensionCount = static_cast<uint32_t>(extensions.size()),
			.ppEnabledExtensionNames = extensions.data(),
		};

#ifndef NDEBUG
		VkDebugUtilsMessengerCreateInfoEXT debugCreateInfo{};

		if (!CheckValidationLayerSupport())
		{
			LETH_CORE_WARN("[Vulkan] Validation layers requested but not available, skipping");
		}
		else
		{
			extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);

			debugCreateInfo = MakeDebugMessengerCreateInfo();

			createInfo.enabledLayerCount = static_cast<uint32_t>(requiredValidationLayers.size());
			createInfo.ppEnabledLayerNames = requiredValidationLayers.data();
			createInfo.pNext = &debugCreateInfo;
			createInfo.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
			createInfo.ppEnabledExtensionNames = extensions.data();
		}
#endif

		if (const VkResult result = vkCreateInstance(&createInfo, nullptr, &m_Instance); result != VK_SUCCESS)
		{
			LETH_CORE_CRITICAL("[Vulkan] failed to create instance: {}.", string_VkResult(result));
			return false;
		}

#ifndef NDEBUG
		if (createInfo.enabledLayerCount > 0)
		{
			const VkDebugUtilsMessengerCreateInfoEXT messengerCreateInfo = MakeDebugMessengerCreateInfo();

			const auto createFn = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
				vkGetInstanceProcAddr(m_Instance, "vkCreateDebugUtilsMessengerEXT"));
			if (createFn)
			{
				if (const VkResult result = createFn(m_Instance, &messengerCreateInfo, nullptr, &m_DebugMessenger);
					result != VK_SUCCESS)
					LETH_CORE_WARN("[Vulkan] Failed to create debug messenger: {}", string_VkResult(result));
			}
		}
#endif

		return CreateSurface();
	}

	bool VkRHIDriver::CheckValidationLayerSupport()
	{
		uint32_t layerCount = 0;
		vkEnumerateInstanceLayerProperties(&layerCount, nullptr);

		std::vector<VkLayerProperties> availableLayers(layerCount);
		vkEnumerateInstanceLayerProperties(&layerCount, availableLayers.data());

		for (const char *layerName : requiredValidationLayers)
		{
			bool found = false;
			for (const auto &layer : availableLayers)
			{
				if (std::strcmp(layerName, layer.layerName) == 0)
				{
					found = true;
					break;
				}
			}
			if (!found)
			{
				LETH_CORE_ERROR("[Vulkan] Validation layer not available: {}", layerName);
				return false;
			}
		}

		m_IsValidationLayersEnabled = true;

		return true;
	}

	bool VkRHIDriver::CreateSurface()
	{
		const auto &handle = display->GetHandle();

		VkResult result = VK_ERROR_EXTENSION_NOT_PRESENT;

		switch (handle.type)
		{
		case NativeWindowType::Win32:
			const VkWin32SurfaceCreateInfoKHR createInfo{
				.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR,
				.hinstance = GetModuleHandle(nullptr),
				.hwnd = static_cast<HWND>(handle.window),
			};

			result = vkCreateWin32SurfaceKHR(m_Instance, &createInfo, nullptr, &m_Surface);
			break;
		}

		if (result != VK_SUCCESS)
		{
			LETH_CORE_ERROR("[Vulkan] Failed to create surface: {}", string_VkResult(result));
			return false;
		}

		return true;
	}
} // namespace leth
