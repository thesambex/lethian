#pragma once

#include <Lethian/Core/RHI/Sprite.hpp>
#include <Lethian/Core/Scene/2D/Camera2D.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <unordered_map>
#include <utility>
#include <vector>

#include <vulkan/vulkan.h>

#include "Buffer.hpp"
#include "CommandBuffer.hpp"
#include "Pipeline.hpp"
#include "Texture.hpp"

namespace leth
{
	class VkDeviceCtx;
	struct TextureData;

	class VkSpriteRenderer
	{
	public:
		explicit VkSpriteRenderer(VkDeviceCtx *deviceCtx);
		~VkSpriteRenderer();

		VkSpriteRenderer(const VkSpriteRenderer &) = delete;
		VkSpriteRenderer &operator=(const VkSpriteRenderer &) = delete;

		[[nodiscard]] bool Create(std::span<const VkFormat> colorFormats);

		[[nodiscard]] TextureHandle CreateTexture(const TextureData &data);
		void DestroyTexture(TextureHandle handle);
		[[nodiscard]] VkImageView GetTextureView(TextureHandle handle) const;

		void Submit(const Camera2D &camera, std::span<const SpriteInstance> sprites,
					std::span<const SpriteBatch> batches);
		void Clear();

		[[nodiscard]] bool Upload(std::uint32_t frameIndex);
		void Draw(VkCommandBuffer cmds, VkFormat colorFormat, const VkExtent2D &extent) const;

		[[nodiscard]] bool IsEmpty() const
		{
			return m_Submissions.empty();
		}

	private:
		struct Texture
		{
			std::unique_ptr<VkTextureCtx> texture;
			VkDescriptorPool pool = VK_NULL_HANDLE;
			VkDescriptorSet set = VK_NULL_HANDLE;
		};

		struct Submission
		{
			Camera2D camera;
			std::vector<SpriteBatch> batches;
		};

		struct InstanceBuffer
		{
			std::unique_ptr<VkBufferCtx> buffer;
			std::size_t capacity = 0;
		};

		[[nodiscard]] bool CreateSetLayout();
		[[nodiscard]] bool CreatePool();
		[[nodiscard]] bool AllocateSet(Texture &texture);

	private:
		VkDeviceCtx *m_DeviceCtx = nullptr;

		VkDescriptorSetLayout m_SetLayout = VK_NULL_HANDLE;
		std::vector<VkDescriptorPool> m_Pools;
		std::vector<std::pair<VkFormat, std::unique_ptr<VkPipelineCtx>>> m_Pipelines;

		std::unordered_map<TextureHandle, Texture> m_Textures;
		std::uint32_t m_LastTextureId = 0;

		VkBufferCtx m_CornerBuffer;
		std::array<InstanceBuffer, MaxFramesInFlight> m_InstanceBuffers;
		std::uint32_t m_FrameIndex = 0;

		std::vector<SpriteInstance> m_Sprites;
		std::vector<Submission> m_Submissions;
	};
} // namespace leth
