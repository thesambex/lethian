#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "../CoreApi.hpp"

namespace leth
{
	struct LETH_CORE_API Image
	{
		std::uint32_t width = 0;
		std::uint32_t height = 0;
		std::vector<std::byte> pixels;
	};
} // namespace leth
