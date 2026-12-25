#include "Dds.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <utility>

namespace
{
	enum HeaderField : std::size_t
	{
		Magic = 0,
		HeaderSize = 1,
		Flags = 2,
		Height = 3,
		Width = 4,
		LinearSize = 5,
		MipCount = 7,
		PixelFormatSize = 19,
		PixelFormatFlags = 20,
		FourCC = 21,
		Caps = 27,
		DxgiFormat = 32,
		Dimension = 33,
		ArraySize = 35,
		FieldCount = 37
	};

	using Header = std::array<std::uint32_t, FieldCount>;

	constexpr std::uint32_t kMagic = 0x20534444;
	constexpr std::uint32_t kDx10 = 0x30315844;
	constexpr std::uint32_t kHeaderSize = 124;
	constexpr std::uint32_t kPixelFormatSize = 32;
	constexpr std::uint32_t kFourCCFlag = 0x4;
	constexpr std::uint32_t kRequiredFlags = 0x1 | 0x2 | 0x4 | 0x1000;
	constexpr std::uint32_t kPitchFlag = 0x8;
	constexpr std::uint32_t kLinearSizeFlag = 0x80000;
	constexpr std::uint32_t kTextureCaps = 0x1000;
	constexpr std::uint32_t kTexture2D = 3;
	constexpr std::uint32_t kMaxDimension = 16384;

	constexpr std::array<std::pair<leth::TextureFormat, std::uint32_t>, 6> kFormats = {
		{{leth::TextureFormat::Rgba8Unorm, 28},
		 {leth::TextureFormat::Rgba8Srgb, 29},
		 {leth::TextureFormat::Bc1Unorm, 71},
		 {leth::TextureFormat::Bc1Srgb, 72},
		 {leth::TextureFormat::Bc3Unorm, 77},
		 {leth::TextureFormat::Bc3Srgb, 78}}};
} // namespace

namespace leth
{
	std::optional<TextureData> ReadDds(std::span<const std::byte> file)
	{
		Header header{};
		if (file.size() < sizeof(header))
			return std::nullopt;
		std::memcpy(header.data(), file.data(), sizeof(header));

		if (header[Magic] != kMagic || header[HeaderSize] != kHeaderSize || header[FourCC] != kDx10 ||
			header[Dimension] != kTexture2D || header[ArraySize] != 1)
			return std::nullopt;

		const auto format = std::ranges::find(kFormats, header[DxgiFormat], [](const auto &entry) { return entry.second; });
		if (format == kFormats.end() || header[Width] == 0 || header[Height] == 0 || header[Width] > kMaxDimension ||
			header[Height] > kMaxDimension)
			return std::nullopt;

		const std::span<const std::byte> pixels = file.subspan(sizeof(header));
		const std::size_t size = GetTextureSize(format->first, header[Width], header[Height]);
		if (pixels.size() < size)
			return std::nullopt;

		return TextureData{.format = format->first,
						   .width = header[Width],
						   .height = header[Height],
						   .data = std::vector<std::byte>(pixels.begin(), pixels.begin() + size)};
	}

	std::vector<std::byte> WriteDds(const TextureData &texture)
	{
		const bool isUncompressed =
			texture.format == TextureFormat::Rgba8Unorm || texture.format == TextureFormat::Rgba8Srgb;

		Header header{};
		header[Magic] = kMagic;
		header[HeaderSize] = kHeaderSize;
		header[Flags] = kRequiredFlags | (isUncompressed ? kPitchFlag : kLinearSizeFlag);
		header[Height] = texture.height;
		header[Width] = texture.width;
		header[LinearSize] = isUncompressed ? texture.width * 4 : static_cast<std::uint32_t>(texture.data.size());
		header[MipCount] = 1;
		header[PixelFormatSize] = kPixelFormatSize;
		header[PixelFormatFlags] = kFourCCFlag;
		header[FourCC] = kDx10;
		header[Caps] = kTextureCaps;
		header[DxgiFormat] =
			std::ranges::find(kFormats, texture.format, [](const auto &entry) { return entry.first; })->second;
		header[Dimension] = kTexture2D;
		header[ArraySize] = 1;

		std::vector<std::byte> file(sizeof(header) + texture.data.size());
		std::memcpy(file.data(), header.data(), sizeof(header));
		std::ranges::copy(texture.data, file.begin() + sizeof(header));
		return file;
	}
} // namespace leth
