#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include <Lethian/Core/Filesystem/FileSource.hpp>

#include "Project.hpp"
#include "TargetPlatform.hpp"

struct CookReport
{
	std::vector<std::string> errors;
	std::size_t cookedCount = 0;
	std::size_t upToDateCount = 0;
	std::size_t removedCount = 0;
};

struct PackResult
{
	bool isSuccess = false;
	std::string error;
	std::size_t fileCount = 0;
	std::uint64_t sourceSize = 0;
	std::uint64_t packedSize = 0;
};

[[nodiscard]] std::filesystem::path GetCookedDir(const Project &project, TargetPlatform platform);

[[nodiscard]] CookReport CookProject(const Project &project, TargetPlatform platform);
[[nodiscard]] PackResult PackAssets(const leth::IFileSource &source, const std::filesystem::path &output);
[[nodiscard]] PackResult PackProject(const Project &project, TargetPlatform platform,
									 const std::filesystem::path &output);
