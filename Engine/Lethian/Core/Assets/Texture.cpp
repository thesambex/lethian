#include "Texture.hpp"

namespace leth
{
	std::size_t GetTextureSize(TextureFormat format, std::uint32_t width, std::uint32_t height)
	{
		const std::size_t blocks = ((static_cast<std::size_t>(width) + 3) / 4) * ((static_cast<std::size_t>(height) + 3) / 4);

		switch (format)
		{
		case TextureFormat::Bc1Unorm:
		case TextureFormat::Bc1Srgb:
			return blocks * 8;
		case TextureFormat::Bc3Unorm:
		case TextureFormat::Bc3Srgb:
			return blocks * 16;
		default:
			return static_cast<std::size_t>(width) * height * 4;
		}
	}

	TextureFormat ToUnorm(TextureFormat format)
	{
		switch (format)
		{
		case TextureFormat::Rgba8Srgb:
			return TextureFormat::Rgba8Unorm;
		case TextureFormat::Bc1Srgb:
			return TextureFormat::Bc1Unorm;
		case TextureFormat::Bc3Srgb:
			return TextureFormat::Bc3Unorm;
		default:
			return format;
		}
	}
} // namespace leth
