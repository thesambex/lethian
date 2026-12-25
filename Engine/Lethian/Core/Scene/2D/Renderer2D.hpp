#pragma once

#include <vector>

#include "../../CoreApi.hpp"
#include "../../RHI/Sprite.hpp"
#include "Camera2D.hpp"

namespace leth
{
	class ARHIDriver;

	class LETH_CORE_API Renderer2D
	{
	public:
		explicit Renderer2D(ARHIDriver &rhi);

		Renderer2D(const Renderer2D &) = delete;
		Renderer2D &operator=(const Renderer2D &) = delete;

		void Begin(const Camera2D &camera);
		void Draw(TextureHandle texture, const SpriteInstance &sprite, int layer = 0, int order = 0);
		void End();

	private:
		struct Entry
		{
			int layer;
			int order;
			TextureHandle texture;
			SpriteInstance sprite;
		};

		[[nodiscard]] bool IsVisible(const SpriteInstance &sprite) const;

	private:
		ARHIDriver &m_Rhi;

		Camera2D m_Camera{};
		Vector2 m_HalfView{0.f, 0.f};

		std::vector<Entry> m_Entries;
		std::vector<SpriteInstance> m_Sprites;
		std::vector<SpriteBatch> m_Batches;
	};
} // namespace leth
