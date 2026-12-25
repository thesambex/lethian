#pragma once

#include <Lethian/Core/Engine/EngineFramework.hpp>

#include <memory>

class GameFramework : public leth::AEngineFramework
{
public:
	explicit GameFramework(const leth::GameMeta &meta);
	~GameFramework();

protected:
	void OnStart() override;
	void OnUpdate() override;
	void OnShutdown() override;

private:
	void RegisterAssets();

	std::unique_ptr<class StudioWindow> m_MainWindow;
};
