#pragma once

#include <array>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include <Lethian/Core/Assets/Texture.hpp>
#include <Lethian/Core/Filesystem/FileSource.hpp>

#include "TargetPlatform.hpp"

enum class ImageCompression
{
	None,
	Bc1,
	Bc3
};

struct ImageAsset
{
	std::array<ImageCompression, kTargetPlatforms.size()> compression{};
	bool isSrgb = true;

	[[nodiscard]] ImageCompression GetCompression(TargetPlatform platform) const
	{
		return compression[static_cast<std::size_t>(platform)];
	}

	void SetCompression(TargetPlatform platform, ImageCompression value)
	{
		compression[static_cast<std::size_t>(platform)] = value;
	}

	bool operator==(const ImageAsset &) const = default;
};

[[nodiscard]] std::span<const ImageCompression> GetSupportedCompressions(TargetPlatform platform);

[[nodiscard]] bool IsImagePath(std::string_view path);
[[nodiscard]] std::string GetImageAssetPath(std::string_view imagePath);

[[nodiscard]] ImageAsset LoadImageAsset(const leth::IFileSource &source, std::string_view imagePath);
[[nodiscard]] bool SaveImageAsset(const std::filesystem::path &dataDir, std::string_view imagePath,
								  const ImageAsset &asset);

[[nodiscard]] leth::TextureData EncodeImage(std::span<const std::byte> file, ImageCompression compression, bool isSrgb);
