#pragma once

#include <Lethian/Core/Defines.hpp>

#if ENV_EDITOR

#include <cstdint>

#include <vulkan/vulkan.h>

namespace leth
{
	class VkDeviceCtx;

	class VkViewportTarget
	{
	public:
		constexpr static VkFormat ColorFormat = VK_FORMAT_B8G8R8A8_SRGB;
		constexpr static VkFormat SampledFormat = VK_FORMAT_B8G8R8A8_UNORM;

		explicit VkViewportTarget(VkDeviceCtx *deviceCtx);
		~VkViewportTarget();

		VkViewportTarget(const VkViewportTarget &) = delete;
		VkViewportTarget &operator=(const VkViewportTarget &) = delete;

		[[nodiscard]] bool Resize(const VkExtent2D &extent);

		[[nodiscard]] bool IsValid() const
		{
			return m_SampledView != VK_NULL_HANDLE;
		}

		[[nodiscard]] VkImage GetImage() const
		{
			return m_Image;
		}

		[[nodiscard]] VkImageView GetColorView() const
		{
			return m_ColorView;
		}

		[[nodiscard]] VkImageView GetSampledView() const
		{
			return m_SampledView;
		}

		[[nodiscard]] const VkExtent2D &GetExtent() const
		{
			return m_Extent;
		}

	private:
		[[nodiscard]] bool CreateImage(const VkExtent2D &extent);
		[[nodiscard]] bool AllocateMemory();
		[[nodiscard]] bool CreateView(VkFormat format, VkImageUsageFlags usage, VkImageView &view);
		void Destroy();

	private:
		VkDeviceCtx *m_DeviceCtx = nullptr;

		VkImage m_Image = VK_NULL_HANDLE;
		VkDeviceMemory m_Memory = VK_NULL_HANDLE;
		VkImageView m_ColorView = VK_NULL_HANDLE;
		VkImageView m_SampledView = VK_NULL_HANDLE;
		VkExtent2D m_Extent{};
	};
} // namespace leth

#endif // ENV_EDITOR
