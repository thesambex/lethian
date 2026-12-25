#pragma once

#include <cstdint>

#include <vulkan/vulkan.h>

namespace leth
{
	class VkDeviceCtx;
	struct TextureData;

	class VkTextureCtx
	{
	public:
		explicit VkTextureCtx(VkDeviceCtx *deviceCtx);
		~VkTextureCtx();

		VkTextureCtx(const VkTextureCtx &) = delete;
		VkTextureCtx &operator=(const VkTextureCtx &) = delete;

		[[nodiscard]] bool Create(const TextureData &texture);

		[[nodiscard]] VkImageView GetView() const
		{
			return m_View;
		}

		[[nodiscard]] VkSampler GetSampler() const
		{
			return m_Sampler;
		}

	private:
		[[nodiscard]] bool CreateImage(std::uint32_t width, std::uint32_t height);
		[[nodiscard]] bool Upload(const TextureData &texture);
		[[nodiscard]] bool CreateView();
		[[nodiscard]] bool CreateSampler();

	private:
		VkDeviceCtx *m_DeviceCtx = nullptr;

		VkFormat m_Format = VK_FORMAT_UNDEFINED;
		VkImage m_Image = VK_NULL_HANDLE;
		VkDeviceMemory m_Memory = VK_NULL_HANDLE;
		VkImageView m_View = VK_NULL_HANDLE;
		VkSampler m_Sampler = VK_NULL_HANDLE;
	};
} // namespace leth
