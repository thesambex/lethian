#include "WinPakReader.hpp"

#include <lz4/lz4.h>

#include <algorithm>
#include <cstring>
#include <limits>
#include <type_traits>
#include <utility>

namespace
{
	constexpr std::uint32_t kPakVersion = 1;
	constexpr std::uint32_t kCompressionNone = 0;
	constexpr std::uint32_t kCompressionLz4 = 1;
	constexpr std::size_t kEntrySize = sizeof(leth::PakEntry);

	static_assert(std::is_trivially_copyable_v<leth::PakHeader>, "PakHeader must be trivially copyable");
	static_assert(std::is_trivially_copyable_v<leth::PakEntry>, "PakEntry must be trivially copyable");

	// Normalizes a lookup path without allocating in the common case.
	// Accepts backslashes and leading "./" or "/" segments.
	std::string_view NormalizeLookupPath(std::string_view path, std::string &buffer)
	{
		while (path.size() >= 2 && path[0] == '.' && (path[1] == '/' || path[1] == '\\'))
			path.remove_prefix(2);
		while (!path.empty() && (path.front() == '/' || path.front() == '\\'))
			path.remove_prefix(1);

		if (path.find('\\') == std::string_view::npos)
			return path;

		buffer.assign(path);
		std::replace(buffer.begin(), buffer.end(), '\\', '/');
		return buffer;
	}
} // namespace

leth::WinPakReader::~WinPakReader()
{
	Close();
}

bool leth::WinPakReader::Open(const std::filesystem::path &pakPath)
{
	Close();
	if (!MapFile(pakPath) || !ParseIndex())
	{
		Close();
		return false;
	}
	return true;
}

void leth::WinPakReader::Close()
{
	if (m_Data)
		::UnmapViewOfFile(m_Data);
	if (m_MappingHandle)
		::CloseHandle(m_MappingHandle);
	if (m_FileHandle != INVALID_HANDLE_VALUE)
		::CloseHandle(m_FileHandle);
	m_FileHandle = INVALID_HANDLE_VALUE;
	m_MappingHandle = nullptr;
	m_Data = nullptr;
	m_Size = 0;
	IndexMap().swap(m_Index);
}

bool leth::WinPakReader::IsOpen() const noexcept
{
	return m_Data != nullptr;
}

std::size_t leth::WinPakReader::GetEntryCount() const noexcept
{
	return m_Index.size();
}

const leth::WinPakReader::EntryInfo *leth::WinPakReader::Find(std::string_view path) const
{
	std::string buffer;
	const std::string_view key = NormalizeLookupPath(path, buffer);
	const auto it = m_Index.find(key);
	return it != m_Index.end() ? &it->second : nullptr;
}

bool leth::WinPakReader::Contains(std::string_view path) const
{
	return Find(path) != nullptr;
}

std::optional<std::uint64_t> leth::WinPakReader::GetSize(std::string_view path) const
{
	const EntryInfo *entry = Find(path);
	if (!entry)
		return std::nullopt;
	return entry->uncompressedSize;
}

std::optional<std::span<const std::byte>> leth::WinPakReader::Read(std::string_view path,
																   std::vector<std::byte> &scratch) const
{
	if (!m_Data)
		return std::nullopt;

	const EntryInfo *entry = Find(path);
	if (!entry)
		return std::nullopt;

	const std::byte *source = m_Data + entry->offset;

	if (entry->compressionMethod == kCompressionNone)
		return std::span<const std::byte>(source, static_cast<std::size_t>(entry->compressedSize));

	const std::size_t uncompressedSize = static_cast<std::size_t>(entry->uncompressedSize);
	scratch.resize(uncompressedSize);
	if (uncompressedSize == 0)
		return std::span<const std::byte>{};

	const int decoded =
		LZ4_decompress_safe(reinterpret_cast<const char *>(source), reinterpret_cast<char *>(scratch.data()),
							static_cast<int>(entry->compressedSize), static_cast<int>(entry->uncompressedSize));
	if (decoded < 0 || static_cast<std::size_t>(decoded) != uncompressedSize)
		return std::nullopt;

	return std::span<const std::byte>(scratch.data(), uncompressedSize);
}

std::optional<std::string_view> leth::WinPakReader::ReadText(std::string_view path,
															 std::vector<std::byte> &scratch) const
{
	const auto bytes = Read(path, scratch);
	if (!bytes.has_value())
		return std::nullopt;
	if (bytes->empty())
		return std::string_view{};
	return std::string_view(reinterpret_cast<const char *>(bytes->data()), bytes->size());
}

bool leth::WinPakReader::ParseIndex()
{
	if (!m_Data || m_Size < sizeof(PakHeader))
		return false;

	PakHeader header{};
	std::memcpy(&header, m_Data, sizeof(header));

	if (std::memcmp(header.magic, "LPAK", sizeof(header.magic)) != 0)
		return false;
	if (header.version != kPakVersion)
		return false;
	if (header.indexOffset > m_Size)
		return false;

	// Every entry takes at least kEntrySize bytes; this also bounds reserve().
	if (header.fileCount > (m_Size - header.indexOffset) / kEntrySize)
		return false;

	m_Index.max_load_factor(0.7f);
	m_Index.reserve(header.fileCount);

	std::size_t cursor = static_cast<std::size_t>(header.indexOffset);

	for (std::uint32_t i = 0; i < header.fileCount; ++i)
	{
		if (m_Size - cursor < kEntrySize)
			return false;

		// memcpy instead of reinterpret_cast: entries start at indexOffset, which is
		// not guaranteed to be aligned (data blocks before it have arbitrary sizes).
		PakEntry raw{};
		std::memcpy(&raw, m_Data + cursor, kEntrySize);
		cursor += kEntrySize;

		if (raw.pathLength == 0 || m_Size - cursor < raw.pathLength)
			return false;

		const auto *pathChars = reinterpret_cast<const char *>(m_Data + cursor);
		cursor += raw.pathLength;

		if (raw.offset > m_Size || raw.compressedSize > m_Size - raw.offset)
			return false;

		if (raw.compressionMethod == kCompressionNone)
		{
			if (raw.compressedSize != raw.uncompressedSize)
				return false;
		}
		else if (raw.compressionMethod == kCompressionLz4)
		{
			// LZ4 block API takes int sizes.
			if (raw.compressedSize > static_cast<std::uint64_t>(std::numeric_limits<int>::max()) ||
				raw.uncompressedSize > static_cast<std::uint64_t>(std::numeric_limits<int>::max()))
				return false;
		}
		else
		{
			return false;
		}

		const EntryInfo info{.offset = raw.offset,
							 .compressedSize = raw.compressedSize,
							 .uncompressedSize = raw.uncompressedSize,
							 .compressionMethod = raw.compressionMethod};

		m_Index.emplace(std::string(pathChars, raw.pathLength), info);
	}

	return true;
}

bool leth::WinPakReader::MapFile(const std::filesystem::path &pakPath)
{
	const HANDLE file = ::CreateFileW(pakPath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
									  FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE)
		return false;

	LARGE_INTEGER fileSize{};
	if (!::GetFileSizeEx(file, &fileSize) || fileSize.QuadPart <= 0 ||
		static_cast<std::uint64_t>(fileSize.QuadPart) >
			static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max()))
	{
		::CloseHandle(file);
		return false;
	}

	const HANDLE mapping = ::CreateFileMappingW(file, nullptr, PAGE_READONLY, 0, 0, nullptr);
	if (!mapping)
	{
		::CloseHandle(file);
		return false;
	}

	void *view = ::MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0);
	if (!view)
	{
		::CloseHandle(mapping);
		::CloseHandle(file);
		return false;
	}

	m_FileHandle = file;
	m_MappingHandle = mapping;
	m_Data = static_cast<const std::byte *>(view);
	m_Size = static_cast<std::size_t>(fileSize.QuadPart);
	return true;
}
