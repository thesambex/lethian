#include "../Utils/Logger.hpp"
#include "../Platform/Display.hpp"
#include "EngineFramework.hpp"

namespace leth
{
	AEngineFramework::AEngineFramework(const GameMeta &meta)
	{
		GameMetaCtx::Get().meta = meta;
	}

	bool AEngineFramework::Initialize()
	{
		LETH_CORE_INFO("[engine] Engine startup started.");

		if (!display->Initialize())
			return false;

		m_IsInitialized = true;

		OnStart();

		LETH_CORE_INFO("[engine] Engine startup finished.");

		return true;
	}

	int AEngineFramework::Run()
	{
		if (!m_IsInitialized)
			return -1;

		m_IsRunning = true;

		while (m_IsRunning && display->PoolEvents())
		{
			OnUpdate();
		}

		LETH_CORE_INFO("[engine] Engine shutdown started.");

		OnShutdown();

		LETH_CORE_INFO("[engine] Engine shutdown finished.");

		return display->GetExitCode();
	}
} // namespace leth
