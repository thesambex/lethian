#pragma once

#include <Lethian/Core/Engine/EngineFramework.hpp>

class GameRuntime : public leth::AEngineFramework
{
public:
	GameRuntime(const leth::GameMeta &meta, std::unique_ptr<leth::IFileSource> assets);
	~GameRuntime();

protected:
	void OnStart() override;
	void OnUpdate() override;
	void OnShutdown() override;
};
