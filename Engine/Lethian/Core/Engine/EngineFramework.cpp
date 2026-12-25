#include "../Utils/Logger.hpp"
#include "../Platform/Display.hpp"
#include "../RHI/RHIDriver.hpp"
#include "EngineFramework.hpp"

namespace leth
{
	AEngineFramework::AEngineFramework(const GameMeta &meta)
	{
		GameMetaCtx::Get().meta = meta;
	}

	AEngineFramework::~AEngineFramework() = default;

	bool AEngineFramework::Initialize()
	{
		LETH_CORE_INFO("[Engine] Engine startup started.");

		if (!display)
		{
			LETH_CORE_CRITICAL("[Engine] Display was not created before initialization.");
			return false;
		}

		if (!display->Initialize())
			return false;

		if (!rhi)
		{
			LETH_CORE_CRITICAL("[Engine] RHI was not created before initialization.");
			return false;
		}

		if (!rhi->Initialize())
			return false;

		m_IsInitialized = true;

		OnStart();

		LETH_CORE_INFO("[Engine] Engine startup finished.");

		return true;
	}

	int AEngineFramework::Run()
	{
		if (!m_IsInitialized || !display)
			return -1;

		m_IsRunning = true;

		while (m_IsRunning && display->PoolEvents())
		{
			OnUpdate();
		}

		LETH_CORE_INFO("[Engine] Engine shutdown started.");

		OnShutdown();

		LETH_CORE_INFO("[Engine] Engine shutdown finished.");

		return display->GetExitCode();
	}
} // namespace leth
