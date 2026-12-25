#include <Lethian/Core/Assets/Texture.hpp>
#include <Lethian/Core/Utils/Logger.hpp>

#include <algorithm>
#include <cmath>

#include <vulkan/vk_enum_string_helper.h>

#include "Device.hpp"
#include "SpriteRenderer.hpp"

#include <SpriteVertex.h>
#include <SpriteFragment.h>

namespace leth
{
	struct SpriteView
	{
		std::array<float, 2> scale;
		std::array<float, 2> offset;
	};

	constexpr std::uint32_t TexturesPerPool = 256;
	constexpr std::size_t MinInstanceCapacity = 1024;

	constexpr std::array<std::array<float, 2>, 6> SpriteCorners = {
		{{0.f, 0.f}, {1.f, 0.f}, {1.f, 1.f}, {0.f, 0.f}, {1.f, 1.f}, {0.f, 1.f}}};

	constexpr std::array SpriteBindings = {
		VkVertexInputBindingDescription{
			.binding = 0, .stride = sizeof(SpriteCorners[0]), .inputRate = VK_VERTEX_INPUT_RATE_VERTEX},
		VkVertexInputBindingDescription{
			.binding = 1, .stride = sizeof(SpriteInstance), .inputRate = VK_VERTEX_INPUT_RATE_INSTANCE}};

	constexpr std::array SpriteAttributes = {
		VkVertexInputAttributeDescription{.location = 0, .binding = 0, .format = VK_FORMAT_R32G32_SFLOAT, .offset = 0},
		VkVertexInputAttributeDescription{.location = 1,
										  .binding = 1,
										  .format = VK_FORMAT_R32G32_SFLOAT,
										  .offset = offsetof(SpriteInstance, position)},
		VkVertexInputAttributeDescription{
			.location = 2, .binding = 1, .format = VK_FORMAT_R32G32_SFLOAT, .offset = offsetof(SpriteInstance, size)},
		VkVertexInputAttributeDescription{
			.location = 3, .binding = 1, .format = VK_FORMAT_R32G32_SFLOAT, .offset = offsetof(SpriteInstance, uvMin)},
		VkVertexInputAttributeDescription{
			.location = 4, .binding = 1, .format = VK_FORMAT_R32G32_SFLOAT, .offset = offsetof(SpriteInstance, uvMax)},
		VkVertexInputAttributeDescription{
			.location = 5, .binding = 1, .format = VK_FORMAT_R32_SFLOAT, .offset = offsetof(SpriteInstance, rotation)},
		VkVertexInputAttributeDescription{.location = 6,
										  .binding = 1,
										  .format = VK_FORMAT_R8G8B8A8_UNORM,
										  .offset = offsetof(SpriteInstance, color)}};

	VkSpriteRenderer::VkSpriteRenderer(VkDeviceCtx *deviceCtx) : m_DeviceCtx(deviceCtx), m_CornerBuffer(deviceCtx)
	{
	}

	VkSpriteRenderer::~VkSpriteRenderer()
	{
		const VkDevice device = m_DeviceCtx->GetLogicalDevice();

		for (const VkDescriptorPool pool : m_Pools)
			vkDestroyDescriptorPool(device, pool, nullptr);

		vkDestroyDescriptorSetLayout(device, m_SetLayout, nullptr);
	}

	bool VkSpriteRenderer::Create(std::span<const VkFormat> colorFormats)
	{
		if (!CreateSetLayout() || !m_CornerBuffer.Create(std::as_bytes(std::span(SpriteCorners)),
														 VK_BUFFER_USAGE_VERTEX_BUFFER_BIT))
			return false;

		const VkPushConstantRange pushConstants{
			.stageFlags = VK_SHADER_STAGE_VERTEX_BIT, .offset = 0, .size = sizeof(SpriteView)};

		for (const VkFormat format : colorFormats)
		{
			auto pipeline = std::make_unique<VkPipelineCtx>(m_DeviceCtx);
			if (!pipeline->Create({.vertexShader = std::as_bytes(std::span(SpriteVertexShader)),
								   .fragmentShader = std::as_bytes(std::span(SpriteFragmentShader)),
								   .colorFormat = format,
								   .bindings = SpriteBindings,
								   .attributes = SpriteAttributes,
								   .setLayouts = std::span(&m_SetLayout, 1),
								   .pushConstants = std::span(&pushConstants, 1),
								   .isBlendEnabled = true}))
				return false;

			m_Pipelines.emplace_back(format, std::move(pipeline));
		}

		return true;
	}

	TextureHandle VkSpriteRenderer::CreateTexture(const TextureData &data)
	{
		if (data.data.size() != GetTextureSize(data.format, data.width, data.height))
		{
			LETH_CORE_ERROR("[Vulkan] Texture data does not match its size: {}x{}", data.width, data.height);
			return TextureHandle::Invalid;
		}

		Texture texture{.texture = std::make_unique<VkTextureCtx>(m_DeviceCtx)};
		if (!texture.texture->Create(data) || !AllocateSet(texture))
			return TextureHandle::Invalid;

		const auto handle = static_cast<TextureHandle>(++m_LastTextureId);
		m_Textures.emplace(handle, std::move(texture));
		return handle;
	}

	void VkSpriteRenderer::DestroyTexture(TextureHandle handle)
	{
		const auto texture = m_Textures.find(handle);
		if (texture == m_Textures.end())
			return;

		const VkDevice device = m_DeviceCtx->GetLogicalDevice();

		vkDeviceWaitIdle(device);
		vkFreeDescriptorSets(device, texture->second.pool, 1, &texture->second.set);
		m_Textures.erase(texture);
	}

	VkImageView VkSpriteRenderer::GetTextureView(TextureHandle handle) const
	{
		const auto texture = m_Textures.find(handle);
		return texture != m_Textures.end() ? texture->second.texture->GetView() : VK_NULL_HANDLE;
	}

	void VkSpriteRenderer::Submit(const Camera2D &camera, std::span<const SpriteInstance> sprites,
								  std::span<const SpriteBatch> batches)
	{
		if (sprites.empty() || batches.empty())
			return;

		const auto base = static_cast<std::uint32_t>(m_Sprites.size());
		Submission submission{.camera = camera};

		for (SpriteBatch batch : batches)
		{
			if (batch.first > sprites.size() || batch.count > sprites.size() - batch.first)
			{
				LETH_CORE_ERROR("[Vulkan] Sprite batch is out of range: {} + {}", batch.first, batch.count);
				continue;
			}

			batch.first += base;
			submission.batches.push_back(batch);
		}

		m_Sprites.insert(m_Sprites.end(), sprites.begin(), sprites.end());
		m_Submissions.push_back(std::move(submission));
	}

	void VkSpriteRenderer::Clear()
	{
		m_Sprites.clear();
		m_Submissions.clear();
	}

	bool VkSpriteRenderer::Upload(std::uint32_t frameIndex)
	{
		m_FrameIndex = frameIndex;

		if (m_Sprites.empty())
			return true;

		InstanceBuffer &target = m_InstanceBuffers[frameIndex];

		if (target.capacity < m_Sprites.size())
		{
			const std::size_t capacity = std::max({MinInstanceCapacity, target.capacity * 2, m_Sprites.size()});

			target.capacity = 0;
			target.buffer = std::make_unique<VkBufferCtx>(m_DeviceCtx);
			if (!target.buffer->Create(capacity * sizeof(SpriteInstance), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT))
				return false;

			target.capacity = capacity;
		}

		return target.buffer->Write(std::as_bytes(std::span(m_Sprites)));
	}

	void VkSpriteRenderer::Draw(VkCommandBuffer cmds, VkFormat colorFormat, const VkExtent2D &extent) const
	{
		const auto pipeline = std::ranges::find(m_Pipelines, colorFormat, [](const auto &entry) { return entry.first; });
		if (pipeline == m_Pipelines.end() || m_Sprites.empty())
			return;

		const VkPipelineLayout layout = pipeline->second->GetLayout();
		const std::array buffers = {m_CornerBuffer.GetBuffer(), m_InstanceBuffers[m_FrameIndex].buffer->GetBuffer()};
		constexpr std::array<VkDeviceSize, 2> offsets = {0, 0};

		const auto width = static_cast<float>(extent.width);
		const auto height = static_cast<float>(extent.height);

		pipeline->second->Bind(cmds, {.extent = extent, .cullMode = VK_CULL_MODE_NONE});
		vkCmdBindVertexBuffers(cmds, 0, static_cast<std::uint32_t>(buffers.size()), buffers.data(), offsets.data());

		for (const Submission &submission : m_Submissions)
		{
			const Camera2D &camera = submission.camera;
			const float originX = std::floor(width * 0.5f) - std::round(camera.position.x * camera.zoom);
			const float originY = std::floor(height * 0.5f) - std::round(camera.position.y * camera.zoom);

			const SpriteView view{.scale = {2.f * camera.zoom / width, 2.f * camera.zoom / height},
								  .offset = {2.f * originX / width - 1.f, 2.f * originY / height - 1.f}};
			vkCmdPushConstants(cmds, layout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(view), &view);

			for (const SpriteBatch &batch : submission.batches)
			{
				const auto texture = m_Textures.find(batch.texture);
				if (texture == m_Textures.end())
					continue;

				vkCmdBindDescriptorSets(cmds, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 1, &texture->second.set, 0,
										nullptr);
				vkCmdDraw(cmds, static_cast<std::uint32_t>(SpriteCorners.size()), batch.count, 0, batch.first);
			}
		}
	}

	bool VkSpriteRenderer::CreateSetLayout()
	{
		const VkDescriptorSetLayoutBinding binding{.binding = 0,
												   .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
												   .descriptorCount = 1,
												   .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT};
		const VkDescriptorSetLayoutCreateInfo createInfo{.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
														 .bindingCount = 1,
														 .pBindings = &binding};

		if (const VkResult result =
				vkCreateDescriptorSetLayout(m_DeviceCtx->GetLogicalDevice(), &createInfo, nullptr, &m_SetLayout);
			result != VK_SUCCESS)
		{
			LETH_CORE_CRITICAL("[Vulkan] Failed to create sprite descriptor layout: {}", string_VkResult(result));
			return false;
		}

		return true;
	}

	bool VkSpriteRenderer::CreatePool()
	{
		const VkDescriptorPoolSize poolSize{.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
											.descriptorCount = TexturesPerPool};
		const VkDescriptorPoolCreateInfo createInfo{.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
													.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT,
													.maxSets = TexturesPerPool,
													.poolSizeCount = 1,
													.pPoolSizes = &poolSize};

		VkDescriptorPool pool = VK_NULL_HANDLE;
		if (const VkResult result =
				vkCreateDescriptorPool(m_DeviceCtx->GetLogicalDevice(), &createInfo, nullptr, &pool);
			result != VK_SUCCESS)
		{
			LETH_CORE_ERROR("[Vulkan] Failed to create sprite descriptor pool: {}", string_VkResult(result));
			return false;
		}

		m_Pools.push_back(pool);
		return true;
	}

	bool VkSpriteRenderer::AllocateSet(Texture &texture)
	{
		const VkDevice device = m_DeviceCtx->GetLogicalDevice();

		const auto allocate = [&](VkDescriptorPool pool) {
			const VkDescriptorSetAllocateInfo allocateInfo{.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
														   .descriptorPool = pool,
														   .descriptorSetCount = 1,
														   .pSetLayouts = &m_SetLayout};
			if (vkAllocateDescriptorSets(device, &allocateInfo, &texture.set) != VK_SUCCESS)
				return false;

			texture.pool = pool;
			return true;
		};

		const bool isAllocated = std::ranges::any_of(m_Textures.size() < m_Pools.size() * TexturesPerPool
														 ? std::span<const VkDescriptorPool>(m_Pools)
														 : std::span<const VkDescriptorPool>(),
													 allocate);

		if (!isAllocated && (!CreatePool() || !allocate(m_Pools.back())))
		{
			LETH_CORE_ERROR("[Vulkan] Failed to allocate sprite descriptor set.");
			return false;
		}

		const VkDescriptorImageInfo imageInfo{.sampler = texture.texture->GetSampler(),
											  .imageView = texture.texture->GetView(),
											  .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
		const VkWriteDescriptorSet write{.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
										 .dstSet = texture.set,
										 .dstBinding = 0,
										 .descriptorCount = 1,
										 .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
										 .pImageInfo = &imageInfo};
		vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);

		return true;
	}
} // namespace leth
