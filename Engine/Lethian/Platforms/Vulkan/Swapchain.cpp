#include <Lethian/Core/Utils/Logger.hpp>

#include <algorithm>
#include <array>
#include <limits>

#include <vulkan/vk_enum_string_helper.h>

#include "Device.hpp"
#include "Swapchain.hpp"

namespace leth
{
	VkSwapchainCtx::VkSwapchainCtx(VkDeviceCtx *deviceCtx, const VkSurfaceKHR &surface)
		: m_DeviceCtx(deviceCtx), m_Surface(surface)
	{
	}

	VkSwapchainCtx::~VkSwapchainCtx()
	{
		DestroySwapchain();
	}

	void VkSwapchainCtx::DestroySwapchain()
	{
		DestroyImageViews();

		if (m_Swapchain != VK_NULL_HANDLE && m_LogicalDevice != VK_NULL_HANDLE)
		{
			vkDestroySwapchainKHR(m_LogicalDevice, m_Swapchain, nullptr);
			m_Swapchain = VK_NULL_HANDLE;
		}
	}

	bool VkSwapchainCtx::Create(const SwapchainDesc &desc)
	{
		if (!m_DeviceCtx)
			return false;

		m_Desc = desc;
		m_LogicalDevice = m_DeviceCtx->GetLogicalDevice();

		return CreateSwapchain(desc) && CreateImageViews() && CreateSemaphores();
	}

	bool VkSwapchainCtx::Recreate()
	{
		vkDeviceWaitIdle(m_LogicalDevice);

		DestroySwapchain();

		return Create(m_Desc);
	}

	bool VkSwapchainCtx::IsDrawable() const
	{
		VkSurfaceCapabilitiesKHR capabilities{};

		if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(m_DeviceCtx->GetPhysicalDevice(), m_Surface, &capabilities) !=
			VK_SUCCESS)
			return false;

		return capabilities.currentExtent.width > 0 && capabilities.currentExtent.height > 0;
	}

	VkResult VkSwapchainCtx::AcquireNextImage(VkSemaphore imageAvailable)
	{
		return vkAcquireNextImageKHR(m_LogicalDevice, m_Swapchain, (std::numeric_limits<std::uint64_t>::max)(),
									 imageAvailable, VK_NULL_HANDLE, &m_CurrentImageIndex);
	}

	VkResult VkSwapchainCtx::Present()
	{
		const VkPresentInfoKHR presentInfo{.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
										   .waitSemaphoreCount = 1,
										   .pWaitSemaphores = &m_Images[m_CurrentImageIndex].renderFinished,
										   .swapchainCount = 1,
										   .pSwapchains = &m_Swapchain,
										   .pImageIndices = &m_CurrentImageIndex};

		return vkQueuePresentKHR(m_DeviceCtx->GetQueues().present, &presentInfo);
	}

	bool VkSwapchainCtx::CreateSwapchain(const SwapchainDesc &desc)
	{
		const auto &queueFamilies = m_DeviceCtx->GetQueueFamilies();
		const std::array<std::uint32_t, 2> queueFamilyIndices = {queueFamilies.graphicsFamily.value(),
																 queueFamilies.presentFamily.value()};
		const bool isConcurrent = queueFamilyIndices[0] != queueFamilyIndices[1];

		const auto &supportDetails = QuerySwapChainSupport(m_DeviceCtx->GetPhysicalDevice(), m_Surface);

		const VkSurfaceFormat2KHR &surfaceFormat = ChooseSwapChainSurfaceFormat(desc, supportDetails.formats);
		const VkPresentModeKHR &presentMode = ChooseSwapChainPresentMode(desc, supportDetails.presentModes);
		const VkExtent2D &extent = ChooseSwapChainExtent(desc, supportDetails.capabilities);

		m_ImageCount = std::max(desc.imageCount, supportDetails.capabilities.surfaceCapabilities.minImageCount);

		if (supportDetails.capabilities.surfaceCapabilities.maxImageCount > 0)
		{
			m_ImageCount = std::min(m_ImageCount, supportDetails.capabilities.surfaceCapabilities.maxImageCount);
		}

		const VkSwapchainCreateInfoKHR createInfo{
			.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
			.surface = m_Surface,
			.minImageCount = m_ImageCount,
			.imageFormat = surfaceFormat.surfaceFormat.format,
			.imageColorSpace = surfaceFormat.surfaceFormat.colorSpace,
			.imageExtent = extent,
			.imageArrayLayers = 1,
			.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
			.imageSharingMode = isConcurrent ? VK_SHARING_MODE_CONCURRENT : VK_SHARING_MODE_EXCLUSIVE,
			.queueFamilyIndexCount = isConcurrent ? 2u : 0u,
			.pQueueFamilyIndices = isConcurrent ? queueFamilyIndices.data() : nullptr,
			.preTransform = supportDetails.capabilities.surfaceCapabilities.currentTransform,
			.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
			.presentMode = presentMode,
			.clipped = VK_TRUE,
			.oldSwapchain = VK_NULL_HANDLE};

		if (const VkResult result = vkCreateSwapchainKHR(m_LogicalDevice, &createInfo, nullptr, &m_Swapchain);
			result != VK_SUCCESS)
		{
			LETH_CORE_CRITICAL("[Vulkan] Failed to create swapchain: {}", string_VkResult(result));
			return false;
		}

		m_SwapchainFormat = surfaceFormat.surfaceFormat.format;
		m_SwapchainExtend = extent;

		return true;
	}

	bool VkSwapchainCtx::CreateImageViews()
	{
		std::uint32_t imageCount = 0;

		if (const VkResult result = vkGetSwapchainImagesKHR(m_LogicalDevice, m_Swapchain, &imageCount, nullptr);
			result != VK_SUCCESS || imageCount == 0)
		{
			LETH_CORE_CRITICAL("[Vulkan] Failed to retrieve swapchain image count.");
			return false;
		}

		std::vector<VkImage> images(imageCount);

		VkResult imagesResult = VK_INCOMPLETE;

		do
		{
			imagesResult = vkGetSwapchainImagesKHR(m_LogicalDevice, m_Swapchain, &imageCount, images.data());
			if (imagesResult == VK_INCOMPLETE)
				images.resize(imageCount);
		} while (imagesResult == VK_INCOMPLETE);

		if (imagesResult != VK_SUCCESS)
		{
			LETH_CORE_CRITICAL("[Vulkan] Failed to get swapchain images: {}", string_VkResult(imagesResult));
			return false;
		}

		m_Images.clear();
		m_Images.reserve(imageCount);

		for (std::uint32_t i = 0; i < imageCount; ++i)
		{
			const VkImageViewCreateInfo createInfo{
				.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
				.image = images[i],
				.viewType = VK_IMAGE_VIEW_TYPE_2D,
				.format = m_SwapchainFormat,
				.components = {.r = VK_COMPONENT_SWIZZLE_IDENTITY,
							   .g = VK_COMPONENT_SWIZZLE_IDENTITY,
							   .b = VK_COMPONENT_SWIZZLE_IDENTITY,
							   .a = VK_COMPONENT_SWIZZLE_IDENTITY},
				.subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
									 .baseMipLevel = 0,
									 .levelCount = 1,
									 .baseArrayLayer = 0,
									 .layerCount = 1},
			};

			VkImageView imageView = VK_NULL_HANDLE;
			if (const VkResult res = vkCreateImageView(m_LogicalDevice, &createInfo, nullptr, &imageView);
				res != VK_SUCCESS)
			{
				LETH_CORE_CRITICAL("[Vulkan] Failed to create image view: {}", string_VkResult(res));
				for (const auto &frameContext : m_Images)
				{
					vkDestroyImageView(m_LogicalDevice, frameContext.imageView, nullptr);
				}
				m_Images.clear();
				return false;
			}

			m_Images.push_back({.image = images[i], .imageView = imageView});
		}

		return true;
	}

	bool VkSwapchainCtx::CreateSemaphores()
	{
		const VkSemaphoreCreateInfo createInfo{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};

		for (auto &image : m_Images)
		{
			if (const VkResult result =
					vkCreateSemaphore(m_LogicalDevice, &createInfo, nullptr, &image.renderFinished);
				result != VK_SUCCESS)
			{
				LETH_CORE_CRITICAL("[Vulkan] Failed to create semaphore: {}", string_VkResult(result));
				return false;
			}
		}

		return true;
	}

	void VkSwapchainCtx::DestroyImageViews()
	{
		if (m_LogicalDevice == VK_NULL_HANDLE)
			return;

		for (auto &frameContext : m_Images)
		{
			if (frameContext.imageView != VK_NULL_HANDLE)
			{
				vkDestroyImageView(m_LogicalDevice, frameContext.imageView, nullptr);
				frameContext.imageView = VK_NULL_HANDLE;
			}

			if (frameContext.renderFinished != VK_NULL_HANDLE)
			{
				vkDestroySemaphore(m_LogicalDevice, frameContext.renderFinished, nullptr);
				frameContext.renderFinished = VK_NULL_HANDLE;
			}
		}

		m_Images.clear();
	}

	VkSwapchainCtx::SwapChainSupportDetails VkSwapchainCtx::QuerySwapChainSupport(const VkPhysicalDevice &device,
																				  const VkSurfaceKHR &surface)
	{
		SwapChainSupportDetails details;
		details.capabilities = {.sType = VK_STRUCTURE_TYPE_SURFACE_CAPABILITIES_2_KHR};

		const VkPhysicalDeviceSurfaceInfo2KHR surfaceInfo{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SURFACE_INFO_2_KHR,
														  .surface = surface};

		vkGetPhysicalDeviceSurfaceCapabilities2KHR(device, &surfaceInfo, &details.capabilities);

		uint32_t formatCount = 0;
		vkGetPhysicalDeviceSurfaceFormats2KHR(device, &surfaceInfo, &formatCount, nullptr);
		if (formatCount != 0)
		{
			details.formats.resize(formatCount, VkSurfaceFormat2KHR{.sType = VK_STRUCTURE_TYPE_SURFACE_FORMAT_2_KHR});
			vkGetPhysicalDeviceSurfaceFormats2KHR(device, &surfaceInfo, &formatCount, details.formats.data());
		}

		uint32_t presentModeCount = 0;
		vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface, &presentModeCount, nullptr);
		if (presentModeCount != 0)
		{
			details.presentModes.resize(presentModeCount);
			vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface, &presentModeCount, details.presentModes.data());
		}

		return details;
	}

	VkSurfaceFormat2KHR VkSwapchainCtx::ChooseSwapChainSurfaceFormat(
		const SwapchainDesc &desc, const std::vector<VkSurfaceFormat2KHR> &availableFormats) const
	{
		const VkFormat preferredFormat = desc.isSrgb ? VK_FORMAT_B8G8R8A8_SRGB : VK_FORMAT_B8G8R8A8_UNORM;

		for (const auto &availableFormat : availableFormats)
		{
			if (availableFormat.surfaceFormat.format == preferredFormat &&
				availableFormat.surfaceFormat.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
			{
				return availableFormat;
			}
		}

		return availableFormats[0];
	}

	VkPresentModeKHR VkSwapchainCtx::ChooseSwapChainPresentMode(
		const SwapchainDesc &desc, const std::vector<VkPresentModeKHR> &availablePresentModes) const
	{
		if (!desc.isVsyncEnabled)
		{
			for (const VkPresentModeKHR mode : {VK_PRESENT_MODE_IMMEDIATE_KHR, VK_PRESENT_MODE_MAILBOX_KHR})
			{
				if (std::ranges::find(availablePresentModes, mode) != availablePresentModes.end())
					return mode;
			}

			LETH_CORE_WARN("[Vulkan] Vsync cannot be disabled on this device.");
		}

		return VK_PRESENT_MODE_FIFO_KHR;
	}

	VkExtent2D VkSwapchainCtx::ChooseSwapChainExtent(const SwapchainDesc &desc,
													 const VkSurfaceCapabilities2KHR &capabilities) const
	{
		if (capabilities.surfaceCapabilities.currentExtent.width != (std::numeric_limits<uint32_t>::max)())
		{
			return capabilities.surfaceCapabilities.currentExtent;
		}

		VkExtent2D actualExtent = {.width = static_cast<uint32_t>(desc.width),
								   .height = static_cast<uint32_t>(desc.height)};

		actualExtent.width = std::clamp(actualExtent.width, capabilities.surfaceCapabilities.minImageExtent.width,
										capabilities.surfaceCapabilities.maxImageExtent.width);
		actualExtent.height = std::clamp(actualExtent.height, capabilities.surfaceCapabilities.minImageExtent.height,
										 capabilities.surfaceCapabilities.maxImageExtent.height);

		return actualExtent;
	}
} // namespace leth
