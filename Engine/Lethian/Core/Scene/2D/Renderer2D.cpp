#include "Renderer2D.hpp"

#include "../../RHI/RHIDriver.hpp"

#include <algorithm>
#include <cmath>
#include <tuple>

namespace leth
{
	Renderer2D::Renderer2D(ARHIDriver &rhi) : m_Rhi(rhi)
	{
	}

	void Renderer2D::Begin(const Camera2D &camera)
	{
		m_Entries.clear();
		m_Camera = camera;
		m_HalfView = {0.f, 0.f};

		if (camera.zoom <= 0.f)
			return;

		const Vector2 renderSize = m_Rhi.GetRenderSize();
		if (renderSize.x <= 0.f || renderSize.y <= 0.f)
			return;

		const float pixel = 1.f / camera.zoom;
		m_HalfView = {(renderSize.x * 0.5f + 1.f) * pixel, (renderSize.y * 0.5f + 1.f) * pixel};
	}

	void Renderer2D::Draw(TextureHandle texture, const SpriteInstance &sprite, int layer, int order)
	{
		if (texture == TextureHandle::Invalid || !IsVisible(sprite))
			return;

		m_Entries.push_back({.layer = layer, .order = order, .texture = texture, .sprite = sprite});
	}

	void Renderer2D::End()
	{
		std::ranges::stable_sort(m_Entries, {}, [](const Entry &entry) { return std::tuple(entry.layer, entry.order, entry.texture); });

		m_Sprites.clear();
		m_Batches.clear();

		for (const Entry &entry : m_Entries)
		{
			if (m_Batches.empty() || m_Batches.back().texture != entry.texture)
				m_Batches.push_back(
					{.texture = entry.texture, .first = static_cast<std::uint32_t>(m_Sprites.size()), .count = 0});

			m_Sprites.push_back(entry.sprite);
			++m_Batches.back().count;
		}

		m_Entries.clear();
		m_Rhi.SubmitSprites(m_Camera, m_Sprites, m_Batches);
	}

	bool Renderer2D::IsVisible(const SpriteInstance &sprite) const
	{
		if (m_HalfView.x <= 0.f || m_HalfView.y <= 0.f)
			return false;

		Vector2 half{std::abs(sprite.size.x) * 0.5f, std::abs(sprite.size.y) * 0.5f};
		if (sprite.rotation != 0.f)
		{
			const float radius = std::hypot(half.x, half.y);
			half = {radius, radius};
		}

		return std::abs(sprite.position.x - m_Camera.position.x) <= m_HalfView.x + half.x &&
			   std::abs(sprite.position.y - m_Camera.position.y) <= m_HalfView.y + half.y;
	}
} // namespace leth
