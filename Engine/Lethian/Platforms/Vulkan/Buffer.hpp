#pragma once

#include <cstddef>
#include <span>

#include <vulkan/vulkan.h>

namespace leth
{
	class VkDeviceCtx;

	class VkBufferCtx
	{
	public:
		explicit VkBufferCtx(VkDeviceCtx *deviceCtx);
		~VkBufferCtx();

		VkBufferCtx(const VkBufferCtx &) = delete;
		VkBufferCtx &operator=(const VkBufferCtx &) = delete;

		[[nodiscard]] bool Create(std::span<const std::byte> data, VkBufferUsageFlags usage);
		[[nodiscard]] bool Create(std::size_t size, VkBufferUsageFlags usage);
		[[nodiscard]] bool Write(std::span<const std::byte> data);

		[[nodiscard]] VkBuffer GetBuffer() const
		{
			return m_Buffer;
		}

	private:
		VkDeviceCtx *m_DeviceCtx = nullptr;

		VkBuffer m_Buffer = VK_NULL_HANDLE;
		VkDeviceMemory m_Memory = VK_NULL_HANDLE;
	};
} // namespace leth
