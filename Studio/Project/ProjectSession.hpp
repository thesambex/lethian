#pragma once

#include <filesystem>
#include <optional>
#include <string>

#include <Project.hpp>

#include "../Deploy/CookJob.hpp"

namespace leth
{
	class VirtualFileSystem;
}

class ProjectSession
{
public:
	explicit ProjectSession(leth::VirtualFileSystem &vfs);

	bool Open(const std::filesystem::path &path);
	void Cook();
	void Deploy();

	[[nodiscard]] bool Update();

	[[nodiscard]] const Project *GetProject() const
	{
		return m_Project ? &*m_Project : nullptr;
	}

	[[nodiscard]] bool IsBusy() const
	{
		return m_CookJob.IsRunning();
	}

	[[nodiscard]] bool IsFailed() const
	{
		return !m_Error.empty() || m_CookJob.IsFailed();
	}

	[[nodiscard]] const std::string &GetStatus() const
	{
		return m_Error.empty() ? m_CookJob.GetStatus() : m_Error;
	}

private:
	void MountAssets();
	void StartCook(std::optional<std::filesystem::path> package);

private:
	leth::VirtualFileSystem &m_Vfs;

	std::optional<Project> m_Project;
	CookJob m_CookJob;
	std::string m_Error;
};
