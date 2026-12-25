#include "GameInstance.hpp"

#include "../Utils/Logger.hpp"

namespace leth
{
	GameInstance::GameInstance()
	{
		LETH_CORE_INFO("[Game] Started.");
	}

	GameInstance::~GameInstance()
	{
		LETH_CORE_INFO("[Game] Stopped.");
	}

	void GameInstance::Update(float deltaTime)
	{
		m_ElapsedTime += deltaTime;
	}
} // namespace leth
