#include <Lethian/Core/Platform/Display.hpp>
#include <Lethian/Core/Engine/EngineFramework.hpp>
#include <Lethian/Core/Utils/Logger.hpp>
#include <Lethian/Core/Defines.hpp>

#include <vector>

#include <vulkan/vk_enum_string_helper.h>

#include "Device.hpp"
#include "Swapchain.hpp"
#include "RHIDriver.hpp"

namespace leth
{
	const std::vector requiredValidationLayers = {"VK_LAYER_KHRONOS_validation"};

	VkRHIDriver::VkRHIDriver(ADisplay *display) : ARHIDriver(display)
	{
	}

	VkRHIDriver::~VkRHIDriver()
	{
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

		const SwapchainDesc swapchainDesc{.isVsyncEnabled = true,
										  .width = static_cast<std::uint32_t>(display->GetWidth()),
										  .height = static_cast<std::uint32_t>(display->GetHeight()),
										  .imageCount = 3};
		m_SwapchainCtx = new VkSwapchainCtx(m_DeviceCtx, m_Surface);
		if (!m_SwapchainCtx->Create(swapchainDesc))
			return false;

		return true;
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
