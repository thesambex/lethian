#include <Lethian/Core/Utils/Logger.hpp>

#include <limits>

#include <vulkan/vk_enum_string_helper.h>

#include "Device.hpp"
#include "CommandBuffer.hpp"

namespace leth
{
	VkCmdBufferCtx::VkCmdBufferCtx(VkDeviceCtx *deviceCtx) : m_DeviceCtx(deviceCtx)
	{
	}

	VkCmdBufferCtx::~VkCmdBufferCtx()
	{
		if (m_LogicalDevice != VK_NULL_HANDLE)
		{
			vkDeviceWaitIdle(m_LogicalDevice);

			DestroyFrameResources();

			if (m_CmdPool != VK_NULL_HANDLE)
			{
				vkDestroyCommandPool(m_LogicalDevice, m_CmdPool, nullptr);
				m_CmdPool = VK_NULL_HANDLE;
			}
		}
	}

	bool VkCmdBufferCtx::Create()
	{
		if (!m_DeviceCtx)
			return false;

		m_LogicalDevice = m_DeviceCtx->GetLogicalDevice();

		return CreatePool() && CreateResources();
	}

	bool VkCmdBufferCtx::CreatePool()
	{
		const VkCommandPoolCreateInfo createInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
												 .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
												 .queueFamilyIndex = m_DeviceCtx->GetQueueFamilies().graphicsFamily.value()};

		if (const VkResult result = vkCreateCommandPool(m_LogicalDevice, &createInfo, nullptr, &m_CmdPool);
			result != VK_SUCCESS)
		{
			LETH_CORE_CRITICAL("[Vulkan] Failed to create command pool: {}", string_VkResult(result));
			return false;
		}

		return true;
	}

	bool VkCmdBufferCtx::CreateResources()
	{
		const VkCommandBufferAllocateInfo cmdAllocInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
													   .commandPool = m_CmdPool,
													   .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
													   .commandBufferCount = 1};

		const VkSemaphoreTypeCreateInfo semaphoreTypeInfo{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO,
														  .semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE,
														  .initialValue = MaxFramesInFlight};

		const VkSemaphoreCreateInfo timelineCreateInfo{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
													   .pNext = &semaphoreTypeInfo};

		const VkSemaphoreCreateInfo smphCreateInfo{
			.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
		};

		const VkFenceCreateInfo fenceCreateInfo{.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
												.flags = VK_FENCE_CREATE_SIGNALED_BIT};

		if (const VkResult result =
				vkCreateSemaphore(m_LogicalDevice, &timelineCreateInfo, nullptr, &m_TimelineSemaphore);
			result != VK_SUCCESS)
		{
			LETH_CORE_CRITICAL("[Vulkan] Failed to create timeline semaphore: {}", string_VkResult(result));
			return false;
		}

		for (FrameResources &res : m_FrameResources)
		{
			if (const VkResult result =
					vkCreateSemaphore(m_LogicalDevice, &smphCreateInfo, nullptr, &res.imageAvailable);
				result != VK_SUCCESS)
			{
				LETH_CORE_CRITICAL("[Vulkan] Failed to create semaphore: {}", string_VkResult(result));
				return false;
			}

			if (const VkResult result = vkCreateFence(m_LogicalDevice, &fenceCreateInfo, nullptr, &res.fence);
				result != VK_SUCCESS)
			{
				LETH_CORE_CRITICAL("[Vulkan] Failed to create fence: {}", string_VkResult(result));
				return false;
			}

			if (const VkResult result = vkAllocateCommandBuffers(m_LogicalDevice, &cmdAllocInfo, &res.cmds);
				result != VK_SUCCESS)
			{
				LETH_CORE_CRITICAL("[Vulkan] Failed to allocate command buffer: {}", string_VkResult(result));
				return false;
			}
		}

		return true;
	}

	void VkCmdBufferCtx::DestroyFrameResources()
	{
		for (FrameResources &res : m_FrameResources)
		{
			if (res.cmds != VK_NULL_HANDLE && m_CmdPool != VK_NULL_HANDLE)
			{
				vkFreeCommandBuffers(m_LogicalDevice, m_CmdPool, 1, &res.cmds);
				res.cmds = VK_NULL_HANDLE;
			}

			if (res.imageAvailable != VK_NULL_HANDLE)
			{
				vkDestroySemaphore(m_LogicalDevice, res.imageAvailable, nullptr);
				res.imageAvailable = VK_NULL_HANDLE;
			}

			if (res.fence != VK_NULL_HANDLE)
			{
				vkDestroyFence(m_LogicalDevice, res.fence, nullptr);
				res.fence = VK_NULL_HANDLE;
			}
		}

		if (m_TimelineSemaphore != VK_NULL_HANDLE)
		{
			vkDestroySemaphore(m_LogicalDevice, m_TimelineSemaphore, nullptr);
			m_TimelineSemaphore = VK_NULL_HANDLE;
		}
	}

	bool VkCmdBufferCtx::WaitForFrame()
	{
		if (const VkResult result = vkWaitForFences(m_LogicalDevice, 1, &m_FrameResources[m_FrameIndex].fence, VK_TRUE,
													(std::numeric_limits<std::uint64_t>::max)());
			result != VK_SUCCESS)
		{
			LETH_CORE_CRITICAL("[Vulkan] Failed to wait for frame fence: {}", string_VkResult(result));
			return false;
		}

		return true;
	}

	void VkCmdBufferCtx::Begin()
	{
		const VkCommandBuffer cmds = m_FrameResources[m_FrameIndex].cmds;

		const VkCommandBufferBeginInfo beginInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
												 .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};

		vkResetCommandBuffer(cmds, 0);

		if (const VkResult result = vkBeginCommandBuffer(cmds, &beginInfo); result != VK_SUCCESS)
			LETH_CORE_ERROR("[Vulkan] Failed to begin command buffer: {}", string_VkResult(result));
	}

	void VkCmdBufferCtx::End()
	{
		if (const VkResult result = vkEndCommandBuffer(m_FrameResources[m_FrameIndex].cmds); result != VK_SUCCESS)
			LETH_CORE_ERROR("[Vulkan] Failed to end command buffer: {}", string_VkResult(result));
	}

	bool VkCmdBufferCtx::Submit(VkSemaphore renderFinished)
	{
		const FrameResources &frame = m_FrameResources[m_FrameIndex];

		const VkSemaphoreSubmitInfo waitInfo{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
											 .semaphore = frame.imageAvailable,
											 .stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT};

		const VkSemaphoreSubmitInfo signalInfo{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
											   .semaphore = renderFinished,
											   .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT};

		const VkCommandBufferSubmitInfo cmdInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
												.commandBuffer = frame.cmds};

		const VkSubmitInfo2 submitInfo{.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
									   .waitSemaphoreInfoCount = 1,
									   .pWaitSemaphoreInfos = &waitInfo,
									   .commandBufferInfoCount = 1,
									   .pCommandBufferInfos = &cmdInfo,
									   .signalSemaphoreInfoCount = 1,
									   .pSignalSemaphoreInfos = &signalInfo};

		vkResetFences(m_LogicalDevice, 1, &frame.fence);

		if (const VkResult result = vkQueueSubmit2(m_DeviceCtx->GetQueues().graphics, 1, &submitInfo, frame.fence);
			result != VK_SUCCESS)
		{
			LETH_CORE_CRITICAL("[Vulkan] Failed to submit command buffer: {}", string_VkResult(result));
			return false;
		}

		m_FrameIndex = (m_FrameIndex + 1) % MaxFramesInFlight;

		return true;
	}
} // namespace leth
