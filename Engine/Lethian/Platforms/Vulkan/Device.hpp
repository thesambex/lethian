#pragma once

#include <Lethian/Core/RHI/Device.hpp>

#include <optional>
#include <cstdint>

#include <vulkan/vulkan.h>

#include "VulkanApi.hpp"

namespace leth
{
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

		[[nodiscard]] const VkPhysicalDevice &GetPhysical() const
		{
			return physicalDevice;
		}

		[[nodiscard]] const VkDevice &GetLogical() const
		{
			return logicalDevice;
		};

	private:
		[[nodiscard]] static QueueFamilyIndices FindQueueFamilies(const VkPhysicalDevice &device,
																  const VkSurfaceKHR &surface);

		[[nodiscard]] static bool CheckPhysicalDeviceExtensionsSupport(const VkPhysicalDevice &device);

		[[nodiscard]] inline static bool IsQueuesAvailable(const VkPhysicalDevice &device);

		[[nodiscard]] VkQueue GetVkQueue(std::uint32_t familyIndex, std::uint32_t queueIndex);

	private:
		Queues m_Queues{};
		QueueFamilyIndices m_QueueFamilies{};

		VkInstance m_Instance = VK_NULL_HANDLE;
	};
} // namespace leth
