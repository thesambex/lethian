#include <Lethian/Core/Utils/Logger.hpp>

#include <set>
#include <string_view>
#include <algorithm>

#include <vulkan/vulkan.h>
#include <vulkan/vk_enum_string_helper.h>

#include "Swapchain.hpp"
#include "Device.hpp"

namespace leth
{
	const std::vector requiredDeviceExtensions = {VK_KHR_SWAPCHAIN_EXTENSION_NAME,
												  VK_KHR_SYNCHRONIZATION_2_EXTENSION_NAME};

	VkDeviceCtx::VkDeviceCtx(const VkInstance &instance) : m_Instance(instance)
	{
	}

	VkDeviceCtx::~VkDeviceCtx()
	{
		if (logicalDevice != VK_NULL_HANDLE)
		{
			vkDestroyDevice(logicalDevice, nullptr);
			logicalDevice = VK_NULL_HANDLE;
		}
	}

	bool VkDeviceCtx::Create(const VkSurfaceKHR &surface)
	{
		// Select Dedicated, if not present fallback to Integrated
		const auto devices = SuitableDevices(m_Instance, surface);
		if (devices.empty())
		{
			LETH_CORE_CRITICAL("[Vulkan] No suitable GPU found");
			return false;
		}

		auto selected = std::ranges::find_if(
			devices, [](SuitableDevice device) { return device.type == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU; });

		if (selected == devices.end())
		{
			selected = std::ranges::find_if(
				devices, [](SuitableDevice device) { return device.type == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU; });
		}

		if (selected == devices.end())
		{
			LETH_CORE_CRITICAL("[Vulkan] No supported GPU type found");
			return false;
		}

		// Create device
		const auto queueFamilyIndices = FindQueueFamilies(selected->device, surface);

		std::set<std::uint32_t> uniqueQueueFamilies = {queueFamilyIndices.graphicsFamily.value(),
													   queueFamilyIndices.presentFamily.value()};

		std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;

		float queuePriority = 1.f;
		for (std::uint32_t family : uniqueQueueFamilies)
		{
			const VkDeviceQueueCreateInfo createInfo{.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
													 .queueFamilyIndex = family,
													 .queueCount = 1,
													 .pQueuePriorities = &queuePriority};

			queueCreateInfos.push_back(createInfo);
		}

		VkPhysicalDeviceFeatures2 deviceFeatures{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
		vkGetPhysicalDeviceFeatures2(selected->device, &deviceFeatures);

		VkPhysicalDeviceVulkan12Features vk12Features{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
													  .timelineSemaphore = VK_TRUE};

		const VkPhysicalDeviceVulkan13Features vk13Features{.sType =
																VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
															.pNext = &vk12Features,
															.synchronization2 = VK_TRUE,
															.dynamicRendering = VK_TRUE

		};

		VkDeviceCreateInfo deviceCreateInfo{.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
											.pNext = &vk13Features,
											.queueCreateInfoCount = static_cast<uint32_t>(queueCreateInfos.size()),
											.pQueueCreateInfos = queueCreateInfos.data(),
											.enabledExtensionCount =
												static_cast<uint32_t>(requiredDeviceExtensions.size()),
											.ppEnabledExtensionNames = requiredDeviceExtensions.data(),
											.pEnabledFeatures = &deviceFeatures.features};

		if (const VkResult result = vkCreateDevice(selected->device, &deviceCreateInfo, nullptr, &logicalDevice);
			result != VK_SUCCESS)
		{
			LETH_CORE_CRITICAL("[Vulkan] Failed to create logical device: {}", string_VkResult(result));
			return false;
		}

		physicalDevice = selected->device;
		m_QueueFamilies = queueFamilyIndices;
		m_ApiVersion = selected->apiVersion;

		LETH_CORE_INFO("[Vulkan] Using API version {}.{}", VK_API_VERSION_MAJOR(m_ApiVersion),
					   VK_API_VERSION_MINOR(m_ApiVersion));

		// Find queues
		m_Queues.graphics = GetVkQueue(queueFamilyIndices.graphicsFamily.value(), 0);
		m_Queues.present = GetVkQueue(queueFamilyIndices.presentFamily.value(), 0);

		return true;
	}

	std::vector<VkDeviceCtx::SuitableDevice> VkDeviceCtx::SuitableDevices(const VkInstance &instance,
																		  const VkSurfaceKHR &surface)
	{
		std::vector<VkPhysicalDevice> physicalDevices;
		std::vector<SuitableDevice> deviceCandidates;

		std::uint32_t deviceCount = 0;
		vkEnumeratePhysicalDevices(instance, &deviceCount, nullptr);

		if (deviceCount == 0)
		{
			LETH_CORE_CRITICAL("[Vulkan] No video adapters found");
			return deviceCandidates;
		}

		physicalDevices.resize(deviceCount);
		vkEnumeratePhysicalDevices(instance, &deviceCount, physicalDevices.data());

		for (const auto physicalDevice : physicalDevices)
		{
			VkPhysicalDeviceDynamicRenderingFeatures dynamicRenderingFeatures{
				.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES};

			VkPhysicalDeviceFeatures2 deviceFeatures{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
													 .pNext = &dynamicRenderingFeatures};
			vkGetPhysicalDeviceFeatures2(physicalDevice, &deviceFeatures);

			VkPhysicalDeviceProperties2 deviceProperties{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};
			vkGetPhysicalDeviceProperties2(physicalDevice, &deviceProperties);

			if (deviceProperties.properties.deviceType != VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU &&
				deviceProperties.properties.deviceType != VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU)
				continue;

			if (deviceProperties.properties.apiVersion < MinApiVersion)
				continue;

			if (dynamicRenderingFeatures.dynamicRendering != VK_TRUE)
				continue;

			if (!IsQueuesAvailable(physicalDevice))
				continue;

			const bool isExtensionSupported = CheckPhysicalDeviceExtensionsSupport(physicalDevice);
			if (!isExtensionSupported)
				continue;

			if (isExtensionSupported)
			{
				const auto supportDetails = VkSwapchainCtx::QuerySwapChainSupport(physicalDevice, surface);

				const bool isSupported = !supportDetails.formats.empty() && !supportDetails.presentModes.empty();
				if (!isSupported)
					continue;
			}

			deviceCandidates.push_back({.device = physicalDevice,
										.type = deviceProperties.properties.deviceType,
										.apiVersion = std::min(deviceProperties.properties.apiVersion, MaxApiVersion)});
		}

		return deviceCandidates;
	}

	VkDeviceCtx::QueueFamilyIndices VkDeviceCtx::FindQueueFamilies(const VkPhysicalDevice &device,
																   const VkSurfaceKHR &surface)
	{
		QueueFamilyIndices indices;

		std::uint32_t queueFamilyCount = 0;
		vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, nullptr);

		std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
		vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, queueFamilies.data());

		int i = 0;
		for (const auto &queueFamily : queueFamilies)
		{
			if ((queueFamily.queueFlags & VK_QUEUE_GRAPHICS_BIT) && (queueFamily.queueFlags & VK_QUEUE_COMPUTE_BIT))
				indices.graphicsFamily = i;

			if (surface != VK_NULL_HANDLE)
			{
				VkBool32 presentSupport = false;
				vkGetPhysicalDeviceSurfaceSupportKHR(device, i, surface, &presentSupport);

				if (presentSupport)
					indices.presentFamily = i;
			}

			if (indices.IsComplete())
				break;

			i++;
		}

		return indices;
	}

	bool VkDeviceCtx::CheckPhysicalDeviceExtensionsSupport(const VkPhysicalDevice &device)
	{
		uint32_t extensionCount = 0;
		vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, nullptr);

		std::vector<VkExtensionProperties> availableExtensions(extensionCount);
		vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, availableExtensions.data());

		std::set<std::string_view> extensions(requiredDeviceExtensions.begin(), requiredDeviceExtensions.end());
		for (const auto &[extensionName, specVersion] : availableExtensions)
		{
			extensions.erase(extensionName);
		}

		return extensions.empty();
	}

	bool VkDeviceCtx::IsQueuesAvailable(const VkPhysicalDevice &device)
	{
		uint32_t queueCount = 0;
		vkGetPhysicalDeviceQueueFamilyProperties2(device, &queueCount, nullptr);

		return queueCount > 0;
	}

	std::optional<std::uint32_t> VkDeviceCtx::FindMemoryType(std::uint32_t typeBits,
															 VkMemoryPropertyFlags properties) const
	{
		VkPhysicalDeviceMemoryProperties memory{};
		vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memory);

		for (std::uint32_t i = 0; i < memory.memoryTypeCount; ++i)
		{
			if ((typeBits & (1u << i)) && (memory.memoryTypes[i].propertyFlags & properties) == properties)
				return i;
		}

		return std::nullopt;
	}

	VkQueue VkDeviceCtx::GetVkQueue(std::uint32_t familyIndex, std::uint32_t queueIndex)
	{
		const VkDeviceQueueInfo2 queueInfo{.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_INFO_2,
										   .flags = 0,
										   .queueFamilyIndex = familyIndex,
										   .queueIndex = queueIndex};

		VkQueue queue = VK_NULL_HANDLE;

		vkGetDeviceQueue2(logicalDevice, &queueInfo, &queue);

		return queue;
	}
} // namespace leth
