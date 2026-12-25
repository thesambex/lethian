#pragma once

#include <Lethian/Core/RHI/Swapchain.hpp>

#include <vector>

#include <vulkan/vulkan.h>

#include "VulkanApi.hpp"

namespace leth
{
	class VkDeviceCtx;

	class LETH_VULKAN_API VkSwapchainCtx
	{
		struct SwapChainSupportDetails
		{
			VkSurfaceCapabilities2KHR capabilities;
			std::vector<VkSurfaceFormat2KHR> formats;
			std::vector<VkPresentModeKHR> presentModes;
		};

		struct SwapchainImage
		{
			uint32_t imageIndex = 0;

			VkImage image = VK_NULL_HANDLE;
			VkImageView imageView = VK_NULL_HANDLE;
			VkSemaphore renderFinished = VK_NULL_HANDLE;
			VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
		};

	public:
		explicit VkSwapchainCtx(VkDeviceCtx *deviceCtx, const VkSurfaceKHR &surface);
		~VkSwapchainCtx();

		[[nodiscard]] bool Create(const SwapchainDesc &desc);
		[[nodiscard]] bool Recreate();
		[[nodiscard]] bool IsDrawable() const;

		[[nodiscard]] VkResult AcquireNextImage(VkSemaphore imageAvailable);
		[[nodiscard]] VkResult Present();

		[[nodiscard]] SwapchainImage &GetImage(std::uint32_t imageIndex)
		{
			return m_Images[imageIndex];
		}

		[[nodiscard]] const VkExtent2D &GetExtent() const
		{
			return m_SwapchainExtend;
		}

		[[nodiscard]] std::uint32_t GetCurrentImageIndex() const
		{
			return m_CurrentImageIndex;
		}

		[[nodiscard]] std::uint32_t GetImageCount() const
		{
			return m_ImageCount;
		}

		[[nodiscard]] const VkFormat &GetFormat() const
		{
			return m_SwapchainFormat;
		}

		[[nodiscard]] static SwapChainSupportDetails QuerySwapChainSupport(const VkPhysicalDevice &device,
																		   const VkSurfaceKHR &surface);

	private:
		bool CreateSwapchain(const SwapchainDesc &desc);
		bool CreateImageViews();
		bool CreateSemaphores();
		void DestroyImageViews();
		void DestroySwapchain();

		VkSurfaceFormat2KHR ChooseSwapChainSurfaceFormat(
			const std::vector<VkSurfaceFormat2KHR> &availableFormats) const;
		VkPresentModeKHR ChooseSwapChainPresentMode(const std::vector<VkPresentModeKHR> &availablePresentModes) const;
		VkExtent2D ChooseSwapChainExtent(const SwapchainDesc &desc,
										 const VkSurfaceCapabilities2KHR &capabilities) const;

	private:
		SwapchainDesc m_Desc{};

		VkDeviceCtx *m_DeviceCtx = nullptr;

		std::uint32_t m_ImageCount = 0;
		std::uint32_t m_CurrentImageIndex = 0;

		VkDevice m_LogicalDevice = VK_NULL_HANDLE;
		VkSwapchainKHR m_Swapchain = VK_NULL_HANDLE;
		VkSurfaceKHR m_Surface = VK_NULL_HANDLE;
		VkExtent2D m_SwapchainExtend{};
		VkFormat m_SwapchainFormat = VK_FORMAT_UNDEFINED;

		std::vector<SwapchainImage> m_Images;
	};
} // namespace leth
