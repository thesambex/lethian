#pragma once

#include <cstddef>
#include <span>

#include <vulkan/vulkan.h>

namespace leth
{
	class VkDeviceCtx;

	struct VkPipelineDesc
	{
		std::span<const std::byte> vertexShader;
		std::span<const std::byte> fragmentShader;

		VkFormat colorFormat = VK_FORMAT_UNDEFINED;

		std::span<const VkVertexInputBindingDescription> bindings;
		std::span<const VkVertexInputAttributeDescription> attributes;

		std::span<const VkDescriptorSetLayout> setLayouts;
		std::span<const VkPushConstantRange> pushConstants;

		bool isBlendEnabled = false;
	};

	struct VkPipelineState
	{
		VkExtent2D extent{};
		VkCullModeFlags cullMode = VK_CULL_MODE_BACK_BIT;
		VkFrontFace frontFace = VK_FRONT_FACE_CLOCKWISE;
		VkPrimitiveTopology topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
	};

	class VkPipelineCtx
	{
	public:
		explicit VkPipelineCtx(VkDeviceCtx *deviceCtx);
		~VkPipelineCtx();

		VkPipelineCtx(const VkPipelineCtx &) = delete;
		VkPipelineCtx &operator=(const VkPipelineCtx &) = delete;

		[[nodiscard]] bool Create(const VkPipelineDesc &desc);

		void Bind(VkCommandBuffer cmds, const VkPipelineState &state) const;

		[[nodiscard]] VkPipelineLayout GetLayout() const
		{
			return m_Layout;
		}

	private:
		[[nodiscard]] VkShaderModule LoadShader(std::span<const std::byte> data) const;
		[[nodiscard]] bool CreateLayout(const VkPipelineDesc &desc);
		[[nodiscard]] bool CreatePipeline(const VkPipelineDesc &desc, VkShaderModule vertex, VkShaderModule fragment);

	private:
		VkDeviceCtx *m_DeviceCtx = nullptr;

		VkPipelineLayout m_Layout = VK_NULL_HANDLE;
		VkPipeline m_Pipeline = VK_NULL_HANDLE;
	};
} // namespace leth
