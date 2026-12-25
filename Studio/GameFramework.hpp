#pragma once

#include <Lethian/Core/Engine/EngineFramework.hpp>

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
};
