#pragma once

#include <Lethian/Core/Engine/EngineFramework.hpp>

#include <filesystem>
#include <memory>

class GameFramework : public leth::AEngineFramework
{
public:
	GameFramework(const leth::GameMeta &meta, const std::filesystem::path &projectDir);
	~GameFramework();

protected:
	void OnStart() override;
	void OnUpdate() override;
	void OnShutdown() override;

private:
	void RegisterAssets();

	std::filesystem::path m_DataDir;
	std::unique_ptr<class StudioWindow> m_MainWindow;
};
