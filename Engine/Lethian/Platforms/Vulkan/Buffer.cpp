#include <Lethian/Core/Utils/Logger.hpp>

#include <cstring>

#include <vulkan/vk_enum_string_helper.h>

#include "Device.hpp"
#include "Buffer.hpp"

namespace leth
{
	VkBufferCtx::VkBufferCtx(VkDeviceCtx *deviceCtx) : m_DeviceCtx(deviceCtx)
	{
	}

	VkBufferCtx::~VkBufferCtx()
	{
		vkDestroyBuffer(m_DeviceCtx->GetLogicalDevice(), m_Buffer, nullptr);
		vkFreeMemory(m_DeviceCtx->GetLogicalDevice(), m_Memory, nullptr);
	}

	bool VkBufferCtx::Create(std::span<const std::byte> data, VkBufferUsageFlags usage)
	{
		return Create(data.size(), usage) && Write(data);
	}

	bool VkBufferCtx::Create(std::size_t size, VkBufferUsageFlags usage)
	{
		const VkDevice device = m_DeviceCtx->GetLogicalDevice();

		const VkBufferCreateInfo createInfo{.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
											.size = size,
											.usage = usage,
											.sharingMode = VK_SHARING_MODE_EXCLUSIVE};

		if (const VkResult result = vkCreateBuffer(device, &createInfo, nullptr, &m_Buffer); result != VK_SUCCESS)
		{
			LETH_CORE_CRITICAL("[Vulkan] Failed to create buffer: {}", string_VkResult(result));
			return false;
		}

		VkMemoryRequirements requirements{};
		vkGetBufferMemoryRequirements(device, m_Buffer, &requirements);

		const auto memoryType = m_DeviceCtx->FindMemoryType(
			requirements.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
		if (!memoryType)
		{
			LETH_CORE_CRITICAL("[Vulkan] No host visible memory available for the buffer.");
			return false;
		}

		const VkMemoryAllocateInfo allocateInfo{.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
												.allocationSize = requirements.size,
												.memoryTypeIndex = *memoryType};

		if (const VkResult result = vkAllocateMemory(device, &allocateInfo, nullptr, &m_Memory); result != VK_SUCCESS)
		{
			LETH_CORE_CRITICAL("[Vulkan] Failed to allocate buffer memory: {}", string_VkResult(result));
			return false;
		}

		if (const VkResult result = vkBindBufferMemory(device, m_Buffer, m_Memory, 0); result != VK_SUCCESS)
		{
			LETH_CORE_CRITICAL("[Vulkan] Failed to bind buffer memory: {}", string_VkResult(result));
			return false;
		}

		return true;
	}

	bool VkBufferCtx::Write(std::span<const std::byte> data)
	{
		const VkDevice device = m_DeviceCtx->GetLogicalDevice();

		void *mapped = nullptr;
		if (const VkResult result = vkMapMemory(device, m_Memory, 0, VK_WHOLE_SIZE, 0, &mapped); result != VK_SUCCESS)
		{
			LETH_CORE_CRITICAL("[Vulkan] Failed to map buffer memory: {}", string_VkResult(result));
			return false;
		}

		std::memcpy(mapped, data.data(), data.size());
		vkUnmapMemory(device, m_Memory);

		return true;
	}
} // namespace leth
