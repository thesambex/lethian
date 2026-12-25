#pragma once

#include "../CoreApi.hpp"
#include "Vector2.hpp"

struct LETH_CORE_API Rect2D
{
	Vector2 position{0.f, 0.f};
	Vector2 size{0.f, 0.f};

	[[nodiscard]] bool IsEmpty() const
	{
		return size.x <= 0.f || size.y <= 0.f;
	}
};
