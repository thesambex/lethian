#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "../CoreApi.hpp"

namespace leth
{
	enum class TextureFormat
	{
		Rgba8Unorm,
		Rgba8Srgb,
		Bc1Unorm,
		Bc1Srgb,
		Bc3Unorm,
		Bc3Srgb
	};

	struct LETH_CORE_API TextureData
	{
		TextureFormat format = TextureFormat::Rgba8Srgb;
		std::uint32_t width = 0;
		std::uint32_t height = 0;
		std::vector<std::byte> data;
	};

	[[nodiscard]] LETH_CORE_API std::size_t GetTextureSize(TextureFormat format, std::uint32_t width,
														   std::uint32_t height);
	[[nodiscard]] LETH_CORE_API TextureFormat ToUnorm(TextureFormat format);
} // namespace leth
