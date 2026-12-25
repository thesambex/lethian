#pragma once

#include <cstddef>
#include <filesystem>
#include <span>
#include <vector>
#include <cstdint>
#include <string>

#include <Lethian/Core/Assets/Asset.hpp>

class PakWritter
{
public:
	explicit PakWritter() = default;
	~PakWritter() = default;

	[[nodiscard]] bool AddFile(const std::filesystem::path &inputPath, const std::filesystem::path &path);
	[[nodiscard]] bool AddData(std::span<const std::byte> data, const std::string &path);
	[[nodiscard]] bool Write(const std::filesystem::path &output);

	std::vector<char> Compress(std::span<const char> data, int &compressedSize);

private:
	std::uint64_t m_DataOffset = static_cast<std::uint64_t>(sizeof(leth::PakHeader));

	std::vector<std::vector<char>> m_Files;
	std::vector<std::pair<leth::PakEntry, std::string>> m_Entries;
};
