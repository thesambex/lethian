#pragma once

#include <span>

#include "../CoreApi.hpp"
#include "Sprite.hpp"

namespace leth
{
	class ADisplay;
	struct Camera2D;
	struct Image;
	struct TextureData;

	class LETH_CORE_API ARHIDriver
	{
	public:
		ARHIDriver(ADisplay *display);
		virtual ~ARHIDriver() = default;

		[[nodiscard]] virtual bool Initialize() = 0;
		[[nodiscard]] virtual bool RenderFrame() = 0;

		[[nodiscard]] virtual Vector2 GetRenderSize() const = 0;

		[[nodiscard]] TextureHandle CreateTexture(const Image &image);
		[[nodiscard]] virtual TextureHandle CreateTexture(const TextureData &texture) = 0;
		virtual void DestroyTexture(TextureHandle texture) = 0;

		virtual void SubmitSprites(const Camera2D &camera, std::span<const SpriteInstance> sprites,
								   std::span<const SpriteBatch> batches) = 0;

	protected:
		ADisplay *display = nullptr;
	};
} // namespace leth
