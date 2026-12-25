#pragma once

#include <Lethian/Core/RHI/Device.hpp>

#include <optional>
#include <cstdint>

#include <vulkan/vulkan.h>

#include "VulkanApi.hpp"

namespace leth
{
	// Devices below the minimum are rejected; anything above it must be checked with SupportsApiVersion().
	constexpr std::uint32_t MinApiVersion = VK_API_VERSION_1_3;
	constexpr std::uint32_t MaxApiVersion = VK_API_VERSION_1_4;

	class LETH_VULKAN_API VkDeviceCtx : public ADevice<VkPhysicalDevice, VkDevice>
	{
		struct Queues
		{
			VkQueue graphics = VK_NULL_HANDLE;
			VkQueue present = VK_NULL_HANDLE;
		};

		struct QueueFamilyIndices
		{
			std::optional<std::uint32_t> graphicsFamily;
			std::optional<std::uint32_t> presentFamily;

			bool IsComplete() const
			{
				return graphicsFamily.has_value() && presentFamily.has_value();
			}
		};

		struct SuitableDevice
		{
			VkPhysicalDevice device = VK_NULL_HANDLE;
			VkPhysicalDeviceType type;
			std::uint32_t apiVersion = 0;
		};

	public:
		explicit VkDeviceCtx(const VkInstance &instance);
		~VkDeviceCtx();

		[[nodiscard]] bool Create(const VkSurfaceKHR &surface);

		[[nodiscard]] static std::vector<SuitableDevice> SuitableDevices(const VkInstance &instance,
																		 const VkSurfaceKHR &surface);

		[[nodiscard]] const Queues &GetQueues() const
		{
			return m_Queues;
		}

		[[nodiscard]] const QueueFamilyIndices &GetQueueFamilies() const
		{
			return m_QueueFamilies;
		}

		[[nodiscard]] bool SupportsApiVersion(std::uint32_t version) const
		{
			return m_ApiVersion >= version;
		}

		[[nodiscard]] std::optional<std::uint32_t> FindMemoryType(std::uint32_t typeBits,
																  VkMemoryPropertyFlags properties) const;

	private:
		[[nodiscard]] static QueueFamilyIndices FindQueueFamilies(const VkPhysicalDevice &device,
																  const VkSurfaceKHR &surface);

		[[nodiscard]] static bool CheckPhysicalDeviceExtensionsSupport(const VkPhysicalDevice &device);

		[[nodiscard]] inline static bool IsQueuesAvailable(const VkPhysicalDevice &device);

		[[nodiscard]] VkQueue GetVkQueue(std::uint32_t familyIndex, std::uint32_t queueIndex);

	private:
		Queues m_Queues{};
		QueueFamilyIndices m_QueueFamilies{};

		std::uint32_t m_ApiVersion = 0;

		VkInstance m_Instance = VK_NULL_HANDLE;
	};
} // namespace leth
