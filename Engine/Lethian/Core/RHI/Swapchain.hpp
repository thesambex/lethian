#pragma once

#include <cstdint>

#include "../CoreApi.hpp"

namespace leth
{
	struct LETH_CORE_API SwapchainDesc
	{
		std::uint32_t width = 1980;
		std::uint32_t height = 720;

		std::uint32_t imageCount = 3;

		bool isVsyncEnabled = true;
		bool isSrgb = false;
	};
} // namespace leth
