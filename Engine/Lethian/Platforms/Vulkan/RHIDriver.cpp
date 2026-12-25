#include <Lethian/Core/Platform/Display.hpp>
#include <Lethian/Core/Engine/EngineFramework.hpp>
#include <Lethian/Core/Utils/Logger.hpp>
#include <Lethian/Core/Defines.hpp>

#include <vector>

#include <vulkan/vk_enum_string_helper.h>

#include "Device.hpp"
#include "Swapchain.hpp"
#include "CommandBuffer.hpp"
#include "RHIDriver.hpp"

namespace leth
{
	const std::vector requiredValidationLayers = {"VK_LAYER_KHRONOS_validation"};

	VkRHIDriver::VkRHIDriver(ADisplay *display) : ARHIDriver(display)
	{
	}

	VkRHIDriver::~VkRHIDriver()
	{
		if (m_CmdBuffer)
		{
			delete m_CmdBuffer;
			m_CmdBuffer = nullptr;
		}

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
			.imageCount = 3,
			.isVsyncEnabled = true,
		};

		m_SwapchainCtx = new VkSwapchainCtx(m_DeviceCtx, m_Surface);
		if (!m_SwapchainCtx->Create(swapchainDesc))
			return false;

		m_CmdBuffer = new VkCmdBufferCtx(m_DeviceCtx);
		if (!m_CmdBuffer->Create())
			return false;

		return true;
	}

	bool VkRHIDriver::RenderFrame()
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

		m_CmdBuffer->Begin();
		RecordClear({.float32 = {0.f, 1.f, 0.f, 1.f}});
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

	void VkRHIDriver::RecordClear(const VkClearColorValue &color)
	{
		const VkCommandBuffer cmds = m_CmdBuffer->GetCurrentFrame().cmds;
		const auto &image = m_SwapchainCtx->GetImage(m_SwapchainCtx->GetCurrentImageIndex());

		VkImageMemoryBarrier2 barrier{.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
									  .srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
									  .srcAccessMask = VK_ACCESS_2_NONE,
									  .dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
									  .dstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
									  .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
									  .newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
									  .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
									  .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
									  .image = image.image,
									  .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
														   .baseMipLevel = 0,
														   .levelCount = 1,
														   .baseArrayLayer = 0,
														   .layerCount = 1}};

		const VkDependencyInfo dependencyInfo{.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
											  .imageMemoryBarrierCount = 1,
											  .pImageMemoryBarriers = &barrier};

		vkCmdPipelineBarrier2(cmds, &dependencyInfo);

		const VkRenderingAttachmentInfo colorAttachment{.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
														.imageView = image.imageView,
														.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
														.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
														.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
														.clearValue = {.color = color}};

		const VkRenderingInfo renderingInfo{.sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
											.renderArea = {.offset = {0, 0}, .extent = m_SwapchainCtx->GetExtent()},
											.layerCount = 1,
											.colorAttachmentCount = 1,
											.pColorAttachments = &colorAttachment};

		vkCmdBeginRendering(cmds, &renderingInfo);
		vkCmdEndRendering(cmds);

		barrier.srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
		barrier.dstStageMask = VK_PIPELINE_STAGE_2_NONE;
		barrier.dstAccessMask = VK_ACCESS_2_NONE;
		barrier.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
		barrier.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

		vkCmdPipelineBarrier2(cmds, &dependencyInfo);
	}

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
			.apiVersion = VK_API_VERSION_1_4};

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
