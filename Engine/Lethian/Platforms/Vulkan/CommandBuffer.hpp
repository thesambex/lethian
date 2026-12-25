#pragma once

#include <Lethian/Core/RHI/CommandBuffer.hpp>

#include <cstdint>
#include <array>

#include <vulkan/vulkan.h>

#include "VulkanApi.hpp"

namespace leth
{
	struct FrameResources
	{
		VkCommandBuffer cmds = VK_NULL_HANDLE;

		// Signal by the presentation engine once the acquired image is usable.
		VkSemaphore imageAvailable = VK_NULL_HANDLE;

		VkFence fence = VK_NULL_HANDLE;

		std::uint32_t imageIndex = 0;
		std::uint64_t signalValue = 0;
	};

	constexpr static int MaxFramesInFlight = 3;

	class VkDeviceCtx;

	class LETH_VULKAN_API VkCmdBufferCtx : public CmdBuffer
	{
	public:
		explicit VkCmdBufferCtx(VkDeviceCtx *deviceCtx);
		~VkCmdBufferCtx();

		[[nodiscard]] bool Create();

		void Begin() override;
		void End() override;

		[[nodiscard]] bool WaitForFrame();
		[[nodiscard]] bool Submit(VkSemaphore renderFinished);

		[[nodiscard]] const FrameResources &GetCurrentFrame() const
		{
			return m_FrameResources[m_FrameIndex];
		}

	private:
		[[nodiscard]] bool CreatePool();
		[[nodiscard]] bool CreateResources();
		void DestroyFrameResources();

	private:
		VkDeviceCtx *m_DeviceCtx = nullptr;

		std::array<FrameResources, MaxFramesInFlight> m_FrameResources{};

		std::uint32_t m_FrameIndex = 0;

		VkDevice m_LogicalDevice = VK_NULL_HANDLE;
		VkCommandPool m_CmdPool = VK_NULL_HANDLE;
		VkSemaphore m_TimelineSemaphore = VK_NULL_HANDLE;
	};
} // namespace leth
