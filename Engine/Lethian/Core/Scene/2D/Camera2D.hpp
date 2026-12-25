#pragma once

#include "../../CoreApi.hpp"
#include "../../Math/Vector2.hpp"

namespace leth
{
	struct LETH_CORE_API Camera2D
	{
		Vector2 position{0.f, 0.f};
		float zoom = 1.f;
	};
} // namespace leth
