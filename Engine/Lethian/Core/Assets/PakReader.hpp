#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "Asset.hpp"

namespace leth
{
	class WinPakReader;

	class LETH_CORE_API PakReader
	{
	public:
		PakReader();
		~PakReader();

		PakReader(const PakReader &) = delete;
		PakReader &operator=(const PakReader &) = delete;
		PakReader(PakReader &&) noexcept;
		PakReader &operator=(PakReader &&) noexcept;

		[[nodiscard]] bool Open(const std::filesystem::path &pakPath);
		void Close();

		[[nodiscard]] bool IsOpen() const noexcept;
		[[nodiscard]] std::size_t GetEntryCount() const noexcept;
		[[nodiscard]] bool Contains(std::string_view path) const;
		[[nodiscard]] std::optional<std::uint64_t> GetSize(std::string_view path) const;
		[[nodiscard]] std::optional<std::span<const std::byte>> Read(std::string_view path,
																	 std::vector<std::byte> &scratch) const;

		[[nodiscard]] std::optional<std::string_view> ReadText(std::string_view path,
															   std::vector<std::byte> &scratch) const;

	private:
		std::unique_ptr<WinPakReader> m_Reader;
	};
} // namespace leth
