#include <Lethian/Core/Utils/FileSystem.hpp>
#include <Lethian/Core/Utils/Logger.hpp>

#include <array>
#include <cstdint>
#include <cstring>
#include <vector>

#include <vulkan/vk_enum_string_helper.h>

#include "Device.hpp"
#include "Pipeline.hpp"

namespace leth
{
	VkPipelineCtx::VkPipelineCtx(VkDeviceCtx *deviceCtx) : m_DeviceCtx(deviceCtx)
	{
	}

	VkPipelineCtx::~VkPipelineCtx()
	{
		vkDestroyPipeline(m_DeviceCtx->GetLogicalDevice(), m_Pipeline, nullptr);
		vkDestroyPipelineLayout(m_DeviceCtx->GetLogicalDevice(), m_Layout, nullptr);
	}

	bool VkPipelineCtx::Create(const VkPipelineDesc &desc)
	{
		const VkDevice device = m_DeviceCtx->GetLogicalDevice();

		const VkShaderModule vertex = LoadShader(desc.vertexShader);
		const VkShaderModule fragment = LoadShader(desc.fragmentShader);

		const bool isCreated = vertex != VK_NULL_HANDLE && fragment != VK_NULL_HANDLE && CreateLayout(desc) &&
							   CreatePipeline(desc, vertex, fragment);

		vkDestroyShaderModule(device, fragment, nullptr);
		vkDestroyShaderModule(device, vertex, nullptr);

		return isCreated;
	}

	void VkPipelineCtx::Bind(VkCommandBuffer cmds, const VkPipelineState &state) const
	{
		const VkViewport viewport{.x = 0.f,
								  .y = 0.f,
								  .width = static_cast<float>(state.extent.width),
								  .height = static_cast<float>(state.extent.height),
								  .minDepth = 0.f,
								  .maxDepth = 1.f};

		const VkRect2D scissor{.offset = {0, 0}, .extent = state.extent};

		vkCmdBindPipeline(cmds, VK_PIPELINE_BIND_POINT_GRAPHICS, m_Pipeline);
		vkCmdSetViewport(cmds, 0, 1, &viewport);
		vkCmdSetScissor(cmds, 0, 1, &scissor);
		vkCmdSetCullMode(cmds, state.cullMode);
		vkCmdSetFrontFace(cmds, state.frontFace);
		vkCmdSetPrimitiveTopology(cmds, state.topology);
	}

	VkShaderModule VkPipelineCtx::LoadShader(const std::filesystem::path &path) const
	{
		const auto data = FileSystem::ReadBinary(path);
		if (!data || data->empty() || data->size() % sizeof(std::uint32_t) != 0)
		{
			LETH_CORE_CRITICAL("[Vulkan] Failed to read shader: {}", path.string());
			return VK_NULL_HANDLE;
		}

		std::vector<std::uint32_t> code(data->size() / sizeof(std::uint32_t));
		std::memcpy(code.data(), data->data(), data->size());

		const VkShaderModuleCreateInfo createInfo{.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
												  .codeSize = data->size(),
												  .pCode = code.data()};

		VkShaderModule shader = VK_NULL_HANDLE;
		if (const VkResult result =
				vkCreateShaderModule(m_DeviceCtx->GetLogicalDevice(), &createInfo, nullptr, &shader);
			result != VK_SUCCESS)
		{
			LETH_CORE_CRITICAL("[Vulkan] Failed to create shader module: {}", string_VkResult(result));
			return VK_NULL_HANDLE;
		}

		return shader;
	}

	bool VkPipelineCtx::CreateLayout(const VkPipelineDesc &desc)
	{
		const VkPipelineLayoutCreateInfo createInfo{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
			.setLayoutCount = static_cast<std::uint32_t>(desc.setLayouts.size()),
			.pSetLayouts = desc.setLayouts.data(),
			.pushConstantRangeCount = static_cast<std::uint32_t>(desc.pushConstants.size()),
			.pPushConstantRanges = desc.pushConstants.data()};

		if (const VkResult result =
				vkCreatePipelineLayout(m_DeviceCtx->GetLogicalDevice(), &createInfo, nullptr, &m_Layout);
			result != VK_SUCCESS)
		{
			LETH_CORE_CRITICAL("[Vulkan] Failed to create pipeline layout: {}", string_VkResult(result));
			return false;
		}

		return true;
	}

	bool VkPipelineCtx::CreatePipeline(const VkPipelineDesc &desc, VkShaderModule vertex, VkShaderModule fragment)
	{
		const std::array stages = {
			VkPipelineShaderStageCreateInfo{.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
											.stage = VK_SHADER_STAGE_VERTEX_BIT,
											.module = vertex,
											.pName = "main"},
			VkPipelineShaderStageCreateInfo{.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
											.stage = VK_SHADER_STAGE_FRAGMENT_BIT,
											.module = fragment,
											.pName = "main"}};

		const VkPipelineVertexInputStateCreateInfo vertexInput{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
			.vertexBindingDescriptionCount = static_cast<std::uint32_t>(desc.bindings.size()),
			.pVertexBindingDescriptions = desc.bindings.data(),
			.vertexAttributeDescriptionCount = static_cast<std::uint32_t>(desc.attributes.size()),
			.pVertexAttributeDescriptions = desc.attributes.data()};

		const VkPipelineInputAssemblyStateCreateInfo inputAssembly{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
			.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};

		const VkPipelineViewportStateCreateInfo viewport{.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
														 .viewportCount = 1,
														 .scissorCount = 1};

		const VkPipelineRasterizationStateCreateInfo rasterization{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
			.polygonMode = VK_POLYGON_MODE_FILL,
			.lineWidth = 1.f};

		const VkPipelineMultisampleStateCreateInfo multisample{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
			.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT};

		const VkPipelineColorBlendAttachmentState blendAttachment{
			.blendEnable = desc.isBlendEnabled ? VK_TRUE : VK_FALSE,
			.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
			.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
			.colorBlendOp = VK_BLEND_OP_ADD,
			.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
			.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
			.alphaBlendOp = VK_BLEND_OP_ADD,
			.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT |
							  VK_COLOR_COMPONENT_A_BIT};

		const VkPipelineColorBlendStateCreateInfo colorBlend{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
			.attachmentCount = 1,
			.pAttachments = &blendAttachment};

		constexpr std::array dynamicStates = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR,
											  VK_DYNAMIC_STATE_CULL_MODE, VK_DYNAMIC_STATE_FRONT_FACE,
											  VK_DYNAMIC_STATE_PRIMITIVE_TOPOLOGY};

		const VkPipelineDynamicStateCreateInfo dynamicState{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
			.dynamicStateCount = static_cast<std::uint32_t>(dynamicStates.size()),
			.pDynamicStates = dynamicStates.data()};

		const VkPipelineRenderingCreateInfo renderingInfo{.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
														  .colorAttachmentCount = 1,
														  .pColorAttachmentFormats = &desc.colorFormat};

		const VkGraphicsPipelineCreateInfo createInfo{.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
													  .pNext = &renderingInfo,
													  .stageCount = static_cast<std::uint32_t>(stages.size()),
													  .pStages = stages.data(),
													  .pVertexInputState = &vertexInput,
													  .pInputAssemblyState = &inputAssembly,
													  .pViewportState = &viewport,
													  .pRasterizationState = &rasterization,
													  .pMultisampleState = &multisample,
													  .pColorBlendState = &colorBlend,
													  .pDynamicState = &dynamicState,
													  .layout = m_Layout};

		if (const VkResult result = vkCreateGraphicsPipelines(m_DeviceCtx->GetLogicalDevice(), VK_NULL_HANDLE, 1,
															  &createInfo, nullptr, &m_Pipeline);
			result != VK_SUCCESS)
		{
			LETH_CORE_CRITICAL("[Vulkan] Failed to create graphics pipeline: {}", string_VkResult(result));
			return false;
		}

		return true;
	}
} // namespace leth
