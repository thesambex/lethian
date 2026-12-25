#include <Lethian/Core/Assets/Texture.hpp>
#include <Lethian/Core/Utils/Logger.hpp>

#include <vulkan/vk_enum_string_helper.h>

#include "Buffer.hpp"
#include "Device.hpp"
#include "Texture.hpp"

namespace leth
{
	constexpr VkImageSubresourceRange ColorRange{
		.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .baseMipLevel = 0, .levelCount = 1, .baseArrayLayer = 0, .layerCount = 1};

	static VkFormat GetVkFormat(TextureFormat format)
	{
		switch (format)
		{
		case TextureFormat::Rgba8Unorm:
			return VK_FORMAT_R8G8B8A8_UNORM;
		case TextureFormat::Rgba8Srgb:
			return VK_FORMAT_R8G8B8A8_SRGB;
		case TextureFormat::Bc1Unorm:
			return VK_FORMAT_BC1_RGB_UNORM_BLOCK;
		case TextureFormat::Bc1Srgb:
			return VK_FORMAT_BC1_RGB_SRGB_BLOCK;
		case TextureFormat::Bc3Unorm:
			return VK_FORMAT_BC3_UNORM_BLOCK;
		case TextureFormat::Bc3Srgb:
			return VK_FORMAT_BC3_SRGB_BLOCK;
		}
		return VK_FORMAT_UNDEFINED;
	}

	static bool Check(VkResult result, const char *action)
	{
		if (result == VK_SUCCESS)
			return true;

		LETH_CORE_ERROR("[Vulkan] Failed to {}: {}", action, string_VkResult(result));
		return false;
	}

	VkTextureCtx::VkTextureCtx(VkDeviceCtx *deviceCtx) : m_DeviceCtx(deviceCtx)
	{
	}

	VkTextureCtx::~VkTextureCtx()
	{
		const VkDevice device = m_DeviceCtx->GetLogicalDevice();

		vkDestroySampler(device, m_Sampler, nullptr);
		vkDestroyImageView(device, m_View, nullptr);
		vkDestroyImage(device, m_Image, nullptr);
		vkFreeMemory(device, m_Memory, nullptr);
	}

	bool VkTextureCtx::Create(const TextureData &texture)
	{
		m_Format = GetVkFormat(texture.format);
		return CreateImage(texture.width, texture.height) && Upload(texture) && CreateView() && CreateSampler();
	}

	bool VkTextureCtx::CreateImage(std::uint32_t width, std::uint32_t height)
	{
		const VkDevice device = m_DeviceCtx->GetLogicalDevice();

		VkPhysicalDeviceProperties properties{};
		vkGetPhysicalDeviceProperties(m_DeviceCtx->GetPhysicalDevice(), &properties);

		const std::uint32_t maxDimension = properties.limits.maxImageDimension2D;
		if (width == 0 || height == 0 || width > maxDimension || height > maxDimension)
		{
			LETH_CORE_ERROR("[Vulkan] Unsupported texture size: {}x{}", width, height);
			return false;
		}

		constexpr VkFormatFeatureFlags requiredFeatures =
			VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_TRANSFER_DST_BIT;

		VkFormatProperties formatProperties{};
		vkGetPhysicalDeviceFormatProperties(m_DeviceCtx->GetPhysicalDevice(), m_Format, &formatProperties);
		if ((formatProperties.optimalTilingFeatures & requiredFeatures) != requiredFeatures)
		{
			LETH_CORE_ERROR("[Vulkan] Texture format is not supported by the GPU: {}", string_VkFormat(m_Format));
			return false;
		}

		const VkImageCreateInfo createInfo{.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
										   .imageType = VK_IMAGE_TYPE_2D,
										   .format = m_Format,
										   .extent = {.width = width, .height = height, .depth = 1},
										   .mipLevels = 1,
										   .arrayLayers = 1,
										   .samples = VK_SAMPLE_COUNT_1_BIT,
										   .tiling = VK_IMAGE_TILING_OPTIMAL,
										   .usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
										   .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
										   .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};

		if (!Check(vkCreateImage(device, &createInfo, nullptr, &m_Image), "create texture image"))
			return false;

		VkMemoryRequirements requirements{};
		vkGetImageMemoryRequirements(device, m_Image, &requirements);

		const auto memoryType =
			m_DeviceCtx->FindMemoryType(requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
		if (!memoryType)
		{
			LETH_CORE_ERROR("[Vulkan] No device local memory available for the texture.");
			return false;
		}

		const VkMemoryAllocateInfo allocateInfo{.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
												.allocationSize = requirements.size,
												.memoryTypeIndex = *memoryType};

		return Check(vkAllocateMemory(device, &allocateInfo, nullptr, &m_Memory), "allocate texture memory") &&
			   Check(vkBindImageMemory(device, m_Image, m_Memory, 0), "bind texture memory");
	}

	bool VkTextureCtx::Upload(const TextureData &texture)
	{
		const VkDevice device = m_DeviceCtx->GetLogicalDevice();

		VkBufferCtx staging(m_DeviceCtx);
		if (!staging.Create(texture.data, VK_BUFFER_USAGE_TRANSFER_SRC_BIT))
			return false;

		const VkCommandPoolCreateInfo poolInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
											   .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT,
											   .queueFamilyIndex = m_DeviceCtx->GetQueueFamilies().graphicsFamily.value()};

		VkCommandPool pool = VK_NULL_HANDLE;
		if (!Check(vkCreateCommandPool(device, &poolInfo, nullptr, &pool), "create upload command pool"))
			return false;

		const auto submit = [&] {
			const VkCommandBufferAllocateInfo allocateInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
														   .commandPool = pool,
														   .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
														   .commandBufferCount = 1};

			VkCommandBuffer cmds = VK_NULL_HANDLE;
			if (!Check(vkAllocateCommandBuffers(device, &allocateInfo, &cmds), "allocate upload command buffer"))
				return false;

			const VkCommandBufferBeginInfo beginInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
													 .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
			if (!Check(vkBeginCommandBuffer(cmds, &beginInfo), "begin upload command buffer"))
				return false;

			VkImageMemoryBarrier2 barrier{.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
										  .srcStageMask = VK_PIPELINE_STAGE_2_NONE,
										  .srcAccessMask = VK_ACCESS_2_NONE,
										  .dstStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
										  .dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
										  .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
										  .newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
										  .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
										  .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
										  .image = m_Image,
										  .subresourceRange = ColorRange};

			const VkDependencyInfo dependencyInfo{.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
												  .imageMemoryBarrierCount = 1,
												  .pImageMemoryBarriers = &barrier};
			vkCmdPipelineBarrier2(cmds, &dependencyInfo);

			const VkBufferImageCopy region{
				.imageSubresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .layerCount = 1},
				.imageExtent = {.width = texture.width, .height = texture.height, .depth = 1}};
			vkCmdCopyBufferToImage(cmds, staging.GetBuffer(), m_Image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);

			barrier.srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT;
			barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
			barrier.dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
			barrier.dstAccessMask = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
			barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
			barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
			vkCmdPipelineBarrier2(cmds, &dependencyInfo);

			if (!Check(vkEndCommandBuffer(cmds), "end upload command buffer"))
				return false;

			const VkCommandBufferSubmitInfo cmdInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
													.commandBuffer = cmds};
			const VkSubmitInfo2 submitInfo{.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
										   .commandBufferInfoCount = 1,
										   .pCommandBufferInfos = &cmdInfo};

			const VkQueue queue = m_DeviceCtx->GetQueues().graphics;
			return Check(vkQueueSubmit2(queue, 1, &submitInfo, VK_NULL_HANDLE), "submit texture upload") &&
				   Check(vkQueueWaitIdle(queue), "wait for texture upload");
		};

		const bool isUploaded = submit();
		vkDestroyCommandPool(device, pool, nullptr);
		return isUploaded;
	}

	bool VkTextureCtx::CreateView()
	{
		const VkImageViewCreateInfo createInfo{.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
											   .image = m_Image,
											   .viewType = VK_IMAGE_VIEW_TYPE_2D,
											   .format = m_Format,
											   .subresourceRange = ColorRange};

		return Check(vkCreateImageView(m_DeviceCtx->GetLogicalDevice(), &createInfo, nullptr, &m_View),
					 "create texture view");
	}

	bool VkTextureCtx::CreateSampler()
	{
		const VkSamplerCreateInfo createInfo{.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
											 .magFilter = VK_FILTER_NEAREST,
											 .minFilter = VK_FILTER_NEAREST,
											 .mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST,
											 .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
											 .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
											 .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE};

		return Check(vkCreateSampler(m_DeviceCtx->GetLogicalDevice(), &createInfo, nullptr, &m_Sampler),
					 "create texture sampler");
	}
} // namespace leth
