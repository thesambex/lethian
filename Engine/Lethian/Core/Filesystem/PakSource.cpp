#include "PakSource.hpp"

#include "../Assets/Asset.hpp"
#include "../Utils/Logger.hpp"

#include <cstring>
#include <limits>
#include <type_traits>
#include <utility>

#include <lz4/lz4.h>

namespace
{
	constexpr std::uint32_t kPakVersion = 1;
	constexpr std::uint32_t kCompressionNone = 0;
	constexpr std::uint32_t kCompressionLz4 = 1;
	constexpr std::uint64_t kMaxLz4Size = LZ4_MAX_INPUT_SIZE;

	static_assert(std::is_trivially_copyable_v<leth::PakHeader>);
	static_assert(std::is_trivially_copyable_v<leth::PakEntry>);
} // namespace

namespace leth
{
	PakSource::PakSource(std::unique_ptr<IFileBlob> package) : m_Package(std::move(package))
	{
	}

	std::unique_ptr<PakSource> PakSource::Create(std::unique_ptr<IFileBlob> package)
	{
		if (!package)
			return nullptr;

		std::unique_ptr<PakSource> source(new PakSource(std::move(package)));
		if (!source->ParseIndex())
		{
			LETH_CORE_ERROR("[Filesystem] The package is corrupt or has an unsupported version.");
			return nullptr;
		}

		LETH_CORE_INFO("[Filesystem] Mounted package with {} file(s).", source->m_Index.size());
		return source;
	}

	bool PakSource::Exists(std::string_view path) const
	{
		return m_Index.contains(path);
	}

	std::optional<FileData> PakSource::Read(std::string_view path) const
	{
		const auto it = m_Index.find(path);
		if (it == m_Index.end())
			return std::nullopt;

		const Entry &entry = it->second;
		if (entry.compressionMethod == kCompressionNone)
			return FileData(entry.data);

		const auto size = static_cast<std::size_t>(entry.uncompressedSize);
		auto storage = std::make_unique_for_overwrite<std::byte[]>(size);

		const int decoded = LZ4_decompress_safe(reinterpret_cast<const char *>(entry.data.data()),
												reinterpret_cast<char *>(storage.get()),
												static_cast<int>(entry.data.size()), static_cast<int>(size));
		if (decoded < 0 || static_cast<std::size_t>(decoded) != size)
		{
			LETH_CORE_ERROR("[Filesystem] Failed to decompress: {}", path);
			return std::nullopt;
		}

		return FileData(std::move(storage), size);
	}

	std::vector<std::string> PakSource::GetPaths() const
	{
		std::vector<std::string> paths;
		paths.reserve(m_Index.size());
		for (const auto &[path, entry] : m_Index)
			paths.emplace_back(path);
		return paths;
	}

	bool PakSource::ParseIndex()
	{
		const std::span<const std::byte> data = m_Package->GetData();

		PakHeader header{};
		if (data.size() < sizeof(header))
			return false;
		std::memcpy(&header, data.data(), sizeof(header));

		if (std::memcmp(header.magic, "LPAK", sizeof(header.magic)) != 0 || header.version != kPakVersion ||
			header.indexOffset > data.size())
			return false;

		std::span<const std::byte> index = data.subspan(header.indexOffset);
		if (header.fileCount > index.size() / sizeof(PakEntry))
			return false;

		m_Index.reserve(header.fileCount);

		for (std::uint32_t i = 0; i < header.fileCount; ++i)
		{
			PakEntry entry{};
			if (index.size() < sizeof(entry))
				return false;
			std::memcpy(&entry, index.data(), sizeof(entry));
			index = index.subspan(sizeof(entry));

			if (entry.pathLength == 0 || entry.pathLength > index.size())
				return false;
			const std::string_view path(reinterpret_cast<const char *>(index.data()), entry.pathLength);
			index = index.subspan(entry.pathLength);

			if (entry.offset > data.size() || entry.compressedSize > data.size() - entry.offset)
				return false;

			const bool isStored = entry.compressionMethod == kCompressionNone;
			if (!isStored && entry.compressionMethod != kCompressionLz4)
				return false;
			if (isStored && entry.compressedSize != entry.uncompressedSize)
				return false;
			if (!isStored && (entry.compressedSize > static_cast<std::uint64_t>(std::numeric_limits<int>::max()) ||
							  entry.uncompressedSize > kMaxLz4Size))
				return false;

			m_Index.insert_or_assign(path, Entry{.data = data.subspan(static_cast<std::size_t>(entry.offset),
																	  static_cast<std::size_t>(entry.compressedSize)),
												 .uncompressedSize = entry.uncompressedSize,
												 .compressionMethod = entry.compressionMethod});
		}

		return true;
	}
} // namespace leth
