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
		bool RenderFrame() override;

	private:
		bool CreateCtx();

		bool CheckValidationLayerSupport();
		bool CreateSurface();

		void RecordClear(const VkClearColorValue &color);

	private:
		bool m_IsValidationLayersEnabled = false;
		bool m_IsSwapchainDirty = false;

		VkInstance m_Instance = VK_NULL_HANDLE;
		VkSurfaceKHR m_Surface = VK_NULL_HANDLE;

#ifndef NDEBUG
		VkDebugUtilsMessengerEXT m_DebugMessenger = VK_NULL_HANDLE;
#endif

		class VkDeviceCtx *m_DeviceCtx = nullptr;
		class VkSwapchainCtx *m_SwapchainCtx = nullptr;
		class VkCmdBufferCtx *m_CmdBuffer = nullptr;
	};
} // namespace leth
