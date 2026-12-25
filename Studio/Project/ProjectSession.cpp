#include <Lethian/Core/Engine/EngineFramework.hpp>
#include <Lethian/Core/Filesystem/VirtualFileSystem.hpp>
#include <Lethian/Core/Utils/FileSystem.hpp>
#include <Lethian/Core/Utils/Logger.hpp>
#include <Lethian/Platforms/Windows/WindowsStorage.hpp>

#include <utility>

#include "ProjectSession.hpp"

constexpr const char *PackageName = "data.pak";
constexpr TargetPlatform StudioPlatform = TargetPlatform::Windows;

ProjectSession::ProjectSession(leth::VirtualFileSystem &vfs) : m_Vfs(vfs)
{
}

bool ProjectSession::Open(const std::filesystem::path &path)
{
	if (IsBusy())
		return false;

	std::string error;
	auto project = LoadProject(path, error);
	if (!project)
	{
		m_Error = std::move(error);
		LETH_LOG_ERROR("[Studio] {}", m_Error);
		return false;
	}

	m_Project = std::move(project);
	leth::GameMetaCtx::Get().meta = {.majorVersion = m_Project->majorVersion,
									 .minorVersion = m_Project->minorVersion,
									 .versionPatch = m_Project->versionPatch,
									 .name = m_Project->name,
									 .startScene = m_Project->startScene};

	MountAssets();
	Cook();
	return true;
}

void ProjectSession::Cook()
{
	StartCook(std::nullopt);
}

void ProjectSession::Deploy()
{
	StartCook(leth::FileSystem::GetExecutableDir() / PackageName);
}

bool ProjectSession::Update()
{
	if (!m_CookJob.Update())
		return false;

	MountAssets();
	return true;
}

void ProjectSession::MountAssets()
{
	const leth::WindowsStorage storage;

	m_Vfs.UnmountAll();

	const std::filesystem::path cookedDir = GetCookedDir(*m_Project, StudioPlatform);
	std::error_code error;
	if (std::filesystem::is_directory(cookedDir, error))
		m_Vfs.Mount(storage.OpenDirectory(cookedDir));

	if (!m_Vfs.Mount(storage.OpenDirectory(m_Project->dataDir)))
		LETH_LOG_ERROR("[Studio] Failed to map the project data folder.");
}

void ProjectSession::StartCook(std::optional<std::filesystem::path> package)
{
	if (!m_Project || IsBusy())
		return;

	m_Error.clear();
	m_CookJob.Start(*m_Project, StudioPlatform, std::move(package));
}
