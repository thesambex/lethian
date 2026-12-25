#pragma once

#include <Lethian/Core/RHI/RHIDriver.hpp>

#include <vulkan/vulkan.h>

#include "VulkanApi.hpp"

namespace leth
{
	class ADisplay;

	class LETH_VULKAN_API VkRHIDriver : public ARHIDriver
	{
	public:
		explicit VkRHIDriver(ADisplay *display);
		~VkRHIDriver();

		bool Initialize() override;

	private:
		bool CreateCtx();

		bool CheckValidationLayerSupport();
		bool CreateSurface();

	private:
		bool m_IsValidationLayersEnabled = false;

		VkInstance m_Instance = VK_NULL_HANDLE;
		VkSurfaceKHR m_Surface = VK_NULL_HANDLE;

#ifndef NDEBUG
		VkDebugUtilsMessengerEXT m_DebugMessenger = VK_NULL_HANDLE;
#endif

		class VkDeviceCtx *m_DeviceCtx = nullptr;
		class VkSwapchainCtx *m_SwapchainCtx = nullptr;
	};
} // namespace leth
