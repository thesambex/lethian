#pragma once

#include <Lethian/Core/Engine/EngineFramework.hpp>

#include <filesystem>
#include <memory>
#include <optional>

class GameFramework : public leth::AEngineFramework
{
public:
	GameFramework(const leth::GameMeta &meta, leth::ConfigProvider provider,
				  const std::optional<std::filesystem::path> &projectPath);
	~GameFramework();

protected:
	void OnStart() override;
	void OnUpdate() override;
	void OnShutdown() override;

private:
	void RegisterAssets();

	std::optional<std::filesystem::path> m_StartupProject;
	std::unique_ptr<class ProjectSession> m_Session;
	std::unique_ptr<class StudioWindow> m_MainWindow;
};
