#include "ViewportTarget.hpp"

#if ENV_EDITOR

#include <Lethian/Core/Utils/Logger.hpp>

#include <array>

#include <vulkan/vk_enum_string_helper.h>

#include "Device.hpp"

namespace leth
{
	VkViewportTarget::VkViewportTarget(VkDeviceCtx *deviceCtx) : m_DeviceCtx(deviceCtx)
	{
	}

	VkViewportTarget::~VkViewportTarget()
	{
		Destroy();
	}

	bool VkViewportTarget::Resize(const VkExtent2D &extent)
	{
		vkDeviceWaitIdle(m_DeviceCtx->GetLogicalDevice());

		Destroy();

		if (extent.width == 0 || extent.height == 0)
			return false;

		if (!CreateImage(extent) || !AllocateMemory() ||
			!CreateView(ColorFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, m_ColorView) ||
			!CreateView(SampledFormat, VK_IMAGE_USAGE_SAMPLED_BIT, m_SampledView))
		{
			Destroy();
			return false;
		}

		m_Extent = extent;

		return true;
	}

	bool VkViewportTarget::CreateImage(const VkExtent2D &extent)
	{
		const std::array viewFormats = {ColorFormat, SampledFormat};

		const VkImageFormatListCreateInfo formatListInfo{.sType = VK_STRUCTURE_TYPE_IMAGE_FORMAT_LIST_CREATE_INFO,
														 .viewFormatCount =
															 static_cast<std::uint32_t>(viewFormats.size()),
														 .pViewFormats = viewFormats.data()};

		const VkImageCreateInfo createInfo{.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
										   .pNext = &formatListInfo,
										   .flags = VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT,
										   .imageType = VK_IMAGE_TYPE_2D,
										   .format = ColorFormat,
										   .extent = {.width = extent.width, .height = extent.height, .depth = 1},
										   .mipLevels = 1,
										   .arrayLayers = 1,
										   .samples = VK_SAMPLE_COUNT_1_BIT,
										   .tiling = VK_IMAGE_TILING_OPTIMAL,
										   .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
										   .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
										   .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};

		if (const VkResult result = vkCreateImage(m_DeviceCtx->GetLogicalDevice(), &createInfo, nullptr, &m_Image);
			result != VK_SUCCESS)
		{
			LETH_CORE_ERROR("[Vulkan] Failed to create viewport image: {}", string_VkResult(result));
			return false;
		}

		return true;
	}

	bool VkViewportTarget::AllocateMemory()
	{
		const VkDevice device = m_DeviceCtx->GetLogicalDevice();

		VkMemoryRequirements requirements{};
		vkGetImageMemoryRequirements(device, m_Image, &requirements);

		VkPhysicalDeviceMemoryProperties properties{};
		vkGetPhysicalDeviceMemoryProperties(m_DeviceCtx->GetPhysicalDevice(), &properties);

		std::uint32_t memoryType = 0;
		while (memoryType < properties.memoryTypeCount &&
			   (!(requirements.memoryTypeBits & (1u << memoryType)) ||
				!(properties.memoryTypes[memoryType].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)))
			++memoryType;

		if (memoryType == properties.memoryTypeCount)
		{
			LETH_CORE_ERROR("[Vulkan] No device local memory available for the viewport image.");
			return false;
		}

		const VkMemoryAllocateInfo allocateInfo{.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
												.allocationSize = requirements.size,
												.memoryTypeIndex = memoryType};

		if (const VkResult result = vkAllocateMemory(device, &allocateInfo, nullptr, &m_Memory); result != VK_SUCCESS)
		{
			LETH_CORE_ERROR("[Vulkan] Failed to allocate viewport memory: {}", string_VkResult(result));
			return false;
		}

		if (const VkResult result = vkBindImageMemory(device, m_Image, m_Memory, 0); result != VK_SUCCESS)
		{
			LETH_CORE_ERROR("[Vulkan] Failed to bind viewport memory: {}", string_VkResult(result));
			return false;
		}

		return true;
	}

	bool VkViewportTarget::CreateView(VkFormat format, VkImageUsageFlags usage, VkImageView &view)
	{
		const VkImageViewUsageCreateInfo usageInfo{.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_USAGE_CREATE_INFO,
												   .usage = usage};

		const VkImageViewCreateInfo createInfo{.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
											   .pNext = &usageInfo,
											   .image = m_Image,
											   .viewType = VK_IMAGE_VIEW_TYPE_2D,
											   .format = format,
											   .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
																	.baseMipLevel = 0,
																	.levelCount = 1,
																	.baseArrayLayer = 0,
																	.layerCount = 1}};

		if (const VkResult result = vkCreateImageView(m_DeviceCtx->GetLogicalDevice(), &createInfo, nullptr, &view);
			result != VK_SUCCESS)
		{
			LETH_CORE_ERROR("[Vulkan] Failed to create viewport image view: {}", string_VkResult(result));
			return false;
		}

		return true;
	}

	void VkViewportTarget::Destroy()
	{
		const VkDevice device = m_DeviceCtx->GetLogicalDevice();

		vkDestroyImageView(device, m_SampledView, nullptr);
		vkDestroyImageView(device, m_ColorView, nullptr);
		vkDestroyImage(device, m_Image, nullptr);
		vkFreeMemory(device, m_Memory, nullptr);

		m_SampledView = VK_NULL_HANDLE;
		m_ColorView = VK_NULL_HANDLE;
		m_Image = VK_NULL_HANDLE;
		m_Memory = VK_NULL_HANDLE;
		m_Extent = {};
	}
} // namespace leth

#endif // ENV_EDITOR
