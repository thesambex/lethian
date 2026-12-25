#include "Project.hpp"

#include <cstdio>
#include <fstream>

#include <nlohmann/json.hpp>

#include <Lethian/Core/Filesystem/VirtualFileSystem.hpp>

#include "PathUtils.hpp"

namespace
{
	constexpr const char *kProjectName = "Game.json";
	constexpr const char *kCookedName = "cooked";

	bool Contains(const std::filesystem::path &parent, const std::filesystem::path &child)
	{
		const std::filesystem::path relative = child.lexically_relative(parent);
		return !relative.empty() && *relative.begin() != "..";
	}

	Project ReadProject(const std::filesystem::path &path)
	{
		std::ifstream input(path, std::ios::binary);
		if (!input)
			throw std::runtime_error("failed to open " + ToUtf8(path));

		const auto json = nlohmann::json::parse(input);

		Project project;
		project.name = json.at("name").get<std::string>();

		const auto version = json.value("version", std::string("0.0.0"));
		char trailing = 0;
		if (sscanf_s(version.c_str(), "%d.%d.%d%c", &project.majorVersion, &project.minorVersion,
						&project.versionPatch, &trailing, 1u) != 3)
			throw std::runtime_error("\"version\" must look like 1.0.0");

		if (json.contains("scene"))
		{
			const auto scene = leth::VirtualFileSystem::Normalize(json.at("scene").get<std::string>());
			if (!scene)
				throw std::runtime_error("\"scene\" must be a path inside the data folder");
			project.startScene = *scene;
		}

		const std::filesystem::path root = path.parent_path();
		project.file = path;
		project.dataDir = std::filesystem::weakly_canonical(root / FromUtf8(json.value("data", std::string("data"))));
		project.cookedDir = std::filesystem::weakly_canonical(root / kCookedName);

		if (!std::filesystem::is_directory(project.dataDir))
			throw std::runtime_error("data folder not found: " + ToUtf8(project.dataDir));
		if (Contains(project.dataDir, project.cookedDir) || Contains(project.cookedDir, project.dataDir))
			throw std::runtime_error("the data and cooked folders cannot contain each other");

		return project;
	}
} // namespace

std::optional<Project> LoadProject(const std::filesystem::path &path, std::string &error)
{
	try
	{
		std::filesystem::path file = std::filesystem::absolute(path);
		if (std::filesystem::is_directory(file))
			file /= kProjectName;
		return ReadProject(file);
	}
	catch (const std::exception &exception)
	{
		error = std::string("Failed to open the project: ") + exception.what();
		return std::nullopt;
	}
}
