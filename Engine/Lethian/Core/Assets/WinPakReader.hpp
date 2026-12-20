#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

#include "Asset.hpp"

namespace leth
{
	// Windows pak implementation: memory-maps the archive and builds the path index once.
	class WinPakReader
	{
	public:
		WinPakReader() = default;
		~WinPakReader();

		WinPakReader(const WinPakReader &) = delete;
		WinPakReader &operator=(const WinPakReader &) = delete;

		// Opens the pak, memory-maps it and builds the path index.
		// Returns false (and leaves the reader closed) if the file is missing or corrupt.
		[[nodiscard]] bool Open(const std::filesystem::path &pakPath);
		void Close();

		[[nodiscard]] bool IsOpen() const noexcept;
		[[nodiscard]] std::size_t GetEntryCount() const noexcept;
		[[nodiscard]] bool Contains(std::string_view path) const;
		// Uncompressed size in bytes, or nullopt if the entry does not exist.
		[[nodiscard]] std::optional<std::uint64_t> GetSize(std::string_view path) const;

		// Reads an asset (text or binary; the format is opaque bytes).
		// - Stored entries (compressionMethod == 0): zero-copy view into the mapped pak.
		// - LZ4 entries (compressionMethod == 1): decompressed into `scratch`, which is
		//   resized as needed and reused across calls to avoid allocations.
		// The returned view stays valid until Close() is called or `scratch` is modified.
		// Safe to call concurrently from multiple threads if each thread uses its own `scratch`.
		[[nodiscard]] std::optional<std::span<const std::byte>> Read(std::string_view path,
																	 std::vector<std::byte> &scratch) const;

		// Convenience wrapper around Read() for text assets (not NUL-terminated).
		[[nodiscard]] std::optional<std::string_view> ReadText(std::string_view path,
															   std::vector<std::byte> &scratch) const;

	private:
		struct EntryInfo
		{
			std::uint64_t offset;
			std::uint64_t compressedSize;
			std::uint64_t uncompressedSize;
			std::uint32_t compressionMethod;
		};

		struct TransparentStringHash
		{
			using is_transparent = void;

			std::size_t operator()(std::string_view value) const noexcept
			{
				return std::hash<std::string_view>{}(value);
			}
		};

		struct TransparentStringEqual
		{
			using is_transparent = void;

			bool operator()(std::string_view lhs, std::string_view rhs) const noexcept
			{
				return lhs == rhs;
			}
		};

		using IndexMap = std::unordered_map<std::string, EntryInfo, TransparentStringHash, TransparentStringEqual>;

		bool MapFile(const std::filesystem::path &pakPath);
		bool ParseIndex();
		const EntryInfo *Find(std::string_view path) const;

		HANDLE m_FileHandle = INVALID_HANDLE_VALUE;
		HANDLE m_MappingHandle = nullptr;
		const std::byte *m_Data = nullptr;
		std::size_t m_Size = 0;
		IndexMap m_Index;
	};
} // namespace leth
