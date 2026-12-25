#pragma once

#include <cstdint>

#include "../CoreApi.hpp"
#include "../Math/Vector2.hpp"

namespace leth
{
	enum class TextureHandle : std::uint32_t
	{
		Invalid = 0
	};

	struct LETH_CORE_API SpriteInstance
	{
		Vector2 position{0.f, 0.f};
		Vector2 size{0.f, 0.f};
		Vector2 uvMin{0.f, 0.f};
		Vector2 uvMax{1.f, 1.f};
		float rotation = 0.f;
		std::uint32_t color = 0xFFFFFFFF;
	};

	struct LETH_CORE_API SpriteBatch
	{
		TextureHandle texture = TextureHandle::Invalid;
		std::uint32_t first = 0;
		std::uint32_t count = 0;
	};
} // namespace leth
