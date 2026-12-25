#pragma once

#include <filesystem>
#include <optional>
#include <string>

struct Project
{
	std::string name;
	int majorVersion = 0;
	int minorVersion = 0;
	int versionPatch = 0;
	std::string startScene;

	std::filesystem::path file;
	std::filesystem::path dataDir;
	std::filesystem::path cookedDir;
};

[[nodiscard]] std::optional<Project> LoadProject(const std::filesystem::path &path, std::string &error);
