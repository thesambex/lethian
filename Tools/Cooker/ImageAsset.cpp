#include "ImageAsset.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <limits>
#include <map>
#include <memory>
#include <stdexcept>

#include <nlohmann/json.hpp>
#include <stb_dxt.h>
#include <stb_image.h>

#include "PathUtils.hpp"

namespace
{
	constexpr std::string_view kAssetExtension = ".asset";
	constexpr std::array<std::string_view, 5> kImageExtensions = {".png", ".jpg", ".jpeg", ".bmp", ".tga"};
	constexpr std::array<const char *, 3> kCompressionNames = {"none", "bc1", "bc3"};
	constexpr std::array kDesktopCompressions = {ImageCompression::None, ImageCompression::Bc1, ImageCompression::Bc3};
	constexpr std::array kMobileCompressions = {ImageCompression::None};
	constexpr int kMaxDimension = 16384;

	leth::TextureFormat GetFormat(ImageCompression compression, bool isSrgb)
	{
		switch (compression)
		{
		case ImageCompression::Bc1:
			return isSrgb ? leth::TextureFormat::Bc1Srgb : leth::TextureFormat::Bc1Unorm;
		case ImageCompression::Bc3:
			return isSrgb ? leth::TextureFormat::Bc3Srgb : leth::TextureFormat::Bc3Unorm;
		default:
			return isSrgb ? leth::TextureFormat::Rgba8Srgb : leth::TextureFormat::Rgba8Unorm;
		}
	}

	ImageCompression ParseCompression(TargetPlatform platform, const std::string &name)
	{
		const auto found = std::ranges::find(kCompressionNames, name);
		if (found == kCompressionNames.end())
			throw std::runtime_error("unknown compression \"" + name + "\"");

		const auto compression = static_cast<ImageCompression>(found - kCompressionNames.begin());
		const auto supported = GetSupportedCompressions(platform);
		if (std::ranges::find(supported, compression) == supported.end())
			throw std::runtime_error("compression \"" + name + "\" is not supported on " +
									 std::string(GetPlatformName(platform)));
		return compression;
	}

	void CompressBlocks(const unsigned char *pixels, int width, int height, bool hasAlpha, std::byte *output)
	{
		const std::size_t blockSize = hasAlpha ? 16 : 8;

		for (int blockY = 0; blockY < height; blockY += 4)
		{
			for (int blockX = 0; blockX < width; blockX += 4)
			{
				std::array<unsigned char, 64> block;
				for (int y = 0; y < 4; ++y)
				{
					for (int x = 0; x < 4; ++x)
					{
						const std::size_t sourceX = static_cast<std::size_t>(std::min(blockX + x, width - 1));
						const std::size_t sourceY = static_cast<std::size_t>(std::min(blockY + y, height - 1));
						std::memcpy(block.data() + (y * 4 + x) * 4, pixels + (sourceY * width + sourceX) * 4, 4);
					}
				}

				stb_compress_dxt_block(reinterpret_cast<unsigned char *>(output), block.data(), hasAlpha ? 1 : 0,
									   STB_DXT_HIGHQUAL);
				output += blockSize;
			}
		}
	}
} // namespace

std::span<const ImageCompression> GetSupportedCompressions(TargetPlatform platform)
{
	if (platform == TargetPlatform::Windows)
		return kDesktopCompressions;
	return kMobileCompressions;
}

bool IsImagePath(std::string_view path)
{
	std::string lower(path);
	std::ranges::transform(lower, lower.begin(),
						   [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; });
	return std::ranges::any_of(kImageExtensions,
							   [&](std::string_view extension) { return lower.ends_with(extension); });
}

std::string GetImageAssetPath(std::string_view imagePath)
{
	return std::string(imagePath).append(kAssetExtension);
}

ImageAsset LoadImageAsset(const leth::IFileSource &source, std::string_view imagePath)
{
	ImageAsset asset;

	const std::string assetPath = GetImageAssetPath(imagePath);
	if (!source.Exists(assetPath))
		return asset;

	const auto file = source.Read(assetPath);
	if (!file)
		throw std::runtime_error("failed to read " + assetPath);

	try
	{
		const auto json = nlohmann::json::parse(file->GetText());
		asset.isSrgb = json.value("srgb", true);

		if (json.contains("compression"))
		{
			for (const auto &[name, compression] : json.at("compression").get<std::map<std::string, std::string>>())
			{
				const auto platform = FindPlatform(name);
				if (!platform)
					throw std::runtime_error("unknown platform \"" + name + "\"");
				asset.SetCompression(*platform, ParseCompression(*platform, compression));
			}
		}
	}
	catch (const std::exception &error)
	{
		throw std::runtime_error(assetPath + ": " + error.what());
	}

	return asset;
}

bool SaveImageAsset(const std::filesystem::path &dataDir, std::string_view imagePath, const ImageAsset &asset)
{
	nlohmann::ordered_json compression;
	for (const TargetPlatform platform : kTargetPlatforms)
		compression[std::string(GetPlatformName(platform))] =
			kCompressionNames[static_cast<std::size_t>(asset.GetCompression(platform))];

	const nlohmann::ordered_json json = {
		{"type", "image"}, {"compression", std::move(compression)}, {"srgb", asset.isSrgb}};

	std::ofstream output(dataDir / FromUtf8(GetImageAssetPath(imagePath)), std::ios::binary | std::ios::trunc);
	output << json.dump(4) << '\n';
	output.close();
	return !output.fail();
}

leth::TextureData EncodeImage(std::span<const std::byte> file, ImageCompression compression, bool isSrgb)
{
	if (file.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
		throw std::runtime_error("image file is too large");

	const auto *source = reinterpret_cast<const unsigned char *>(file.data());
	const int sourceSize = static_cast<int>(file.size());

	int width = 0;
	int height = 0;
	int channels = 0;
	if (!stbi_info_from_memory(source, sourceSize, &width, &height, &channels))
		throw std::runtime_error(std::string("invalid image: ") + stbi_failure_reason());
	if (width > kMaxDimension || height > kMaxDimension)
		throw std::runtime_error("image is larger than 16384 pixels");

	const std::unique_ptr<unsigned char, decltype(&stbi_image_free)> pixels(
		stbi_load_from_memory(source, sourceSize, &width, &height, &channels, 4), &stbi_image_free);
	if (!pixels)
		throw std::runtime_error(std::string("invalid image: ") + stbi_failure_reason());

	leth::TextureData texture{.format = GetFormat(compression, isSrgb),
							  .width = static_cast<std::uint32_t>(width),
							  .height = static_cast<std::uint32_t>(height)};
	texture.data.resize(leth::GetTextureSize(texture.format, texture.width, texture.height));

	if (compression == ImageCompression::None)
		std::memcpy(texture.data.data(), pixels.get(), texture.data.size());
	else
		CompressBlocks(pixels.get(), width, height, compression == ImageCompression::Bc3, texture.data.data());

	return texture;
}
