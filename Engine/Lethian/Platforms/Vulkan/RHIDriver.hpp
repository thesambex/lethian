#pragma once

#include <Lethian/Core/Config/EngineConfig.hpp>
#include <Lethian/Core/Defines.hpp>
#include <Lethian/Core/RHI/RHIDriver.hpp>

#include <cstdint>
#include <functional>
#include <utility>

#include <vulkan/vulkan.h>

#include "VulkanApi.hpp"

namespace leth
{
	class ADisplay;
	class VirtualFileSystem;

	enum class VkRHIMode
	{
		Game,
		Editor
	};

#if ENV_EDITOR
	struct VkEditorContext
	{
		VkInstance instance = VK_NULL_HANDLE;
		VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
		VkDevice device = VK_NULL_HANDLE;
		VkQueue graphicsQueue = VK_NULL_HANDLE;
		std::uint32_t graphicsFamily = 0;
		std::uint32_t imageCount = 0;
		VkFormat colorFormat = VK_FORMAT_UNDEFINED;
	};
#endif // ENV_EDITOR

	class LETH_VULKAN_API VkRHIDriver : public ARHIDriver
	{
	public:
		VkRHIDriver(ADisplay *display, const VirtualFileSystem &vfs, VkRHIMode mode, const GraphicsConfig &config);
		~VkRHIDriver();

		bool Initialize() override;
		bool RenderFrame() override;

		Vector2 GetRenderSize() const override;

		using ARHIDriver::CreateTexture;
		TextureHandle CreateTexture(const TextureData &texture) override;
		void DestroyTexture(TextureHandle texture) override;

		void SubmitSprites(const Camera2D &camera, std::span<const SpriteInstance> sprites,
						   std::span<const SpriteBatch> batches) override;

#if ENV_EDITOR
		using OverlayCallback = std::function<void(VkCommandBuffer)>;

		[[nodiscard]] VkEditorContext GetEditorContext() const;
		[[nodiscard]] bool ResizeViewport(std::uint32_t width, std::uint32_t height);
		[[nodiscard]] VkImageView GetViewportImageView() const;
		[[nodiscard]] VkImageView GetTextureView(TextureHandle texture) const;

		bool ReloadShaders();

		void SetOverlayCallback(OverlayCallback callback)
		{
			m_OverlayCallback = std::move(callback);
		}
#endif // ENV_EDITOR

	private:
		bool CreateCtx();

		bool CheckValidationLayerSupport();
		bool CreateSurface();

		bool CreateSceneResources();
		bool CreateTrianglePipelines();
		void DestroyTrianglePipelines();
		bool DrawFrame();

		void RecordScene(const VkClearColorValue &color);
		void DrawScene(VkCommandBuffer cmds, const class VkPipelineCtx *pipeline, VkFormat format,
					   const VkExtent2D &extent);
		void DrawTriangle(VkCommandBuffer cmds, const class VkPipelineCtx &pipeline, const VkExtent2D &extent);

#if ENV_EDITOR
		void RecordViewport(const VkClearColorValue &color);
		void RecordOverlay();
#endif // ENV_EDITOR

	private:
		const VirtualFileSystem &m_Vfs;
		VkRHIMode m_Mode;
		GraphicsConfig m_Config;

		bool m_IsValidationLayersEnabled = false;
		bool m_IsSwapchainDirty = false;

		VkInstance m_Instance = VK_NULL_HANDLE;
		VkSurfaceKHR m_Surface = VK_NULL_HANDLE;

#ifndef NDEBUG
		VkDebugUtilsMessengerEXT m_DebugMessenger = VK_NULL_HANDLE;
#endif

		class VkDeviceCtx *m_DeviceCtx = nullptr;
		class VkSwapchainCtx *m_SwapchainCtx = nullptr;
		class VkCmdBufferCtx *m_CmdBuffer = nullptr;
		class VkPipelineCtx *m_Pipeline = nullptr;
		class VkBufferCtx *m_VertexBuffer = nullptr;
		class VkSpriteRenderer *m_SpriteRenderer = nullptr;

#if ENV_EDITOR
		class VkViewportTarget *m_ViewportTarget = nullptr;
		class VkPipelineCtx *m_ViewportPipeline = nullptr;
		OverlayCallback m_OverlayCallback;
#endif // ENV_EDITOR
	};
} // namespace leth
