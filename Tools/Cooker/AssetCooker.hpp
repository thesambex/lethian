#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>

#include <Lethian/Core/Filesystem/FileSource.hpp>

struct CookResult
{
	bool isSuccess = false;
	std::string error;
	std::size_t fileCount = 0;
	std::uint64_t sourceSize = 0;
	std::uint64_t packedSize = 0;
};

[[nodiscard]] CookResult CookAssets(const leth::IFileSource &source, const std::filesystem::path &output);
