#include <utility>

#include "../Utils/Logger.hpp"
#include "../Platform/Display.hpp"
#include "../RHI/RHIDriver.hpp"
#include "EngineFramework.hpp"

namespace leth
{
	AEngineFramework::AEngineFramework(const GameMeta &meta, ConfigProvider config) : config(std::move(config))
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

		display->SetInputEvents(&input);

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

	void AEngineFramework::Tick()
	{
		if (!m_IsRunning)
			return;

		for (const auto &source : inputSources)
			source->Poll(input);

		input.BeginFrame();

		OnUpdate();

		if (!rhi->RenderFrame())
		{
			LETH_CORE_CRITICAL("[Engine] Failed to render frame.");
			m_IsRenderFailed = true;
			m_IsRunning = false;
		}
	}

	int AEngineFramework::Run()
	{
		if (!m_IsInitialized || !display)
			return -1;

		m_IsRunning = true;

		display->SetFrameCallback([this] { Tick(); });

		while (m_IsRunning && display->PoolEvents())
		{
			Tick();
		}

		display->SetFrameCallback(nullptr);

		LETH_CORE_INFO("[Engine] Engine shutdown started.");

		OnShutdown();

		LETH_CORE_INFO("[Engine] Engine shutdown finished.");

		return m_IsRenderFailed ? -1 : display->GetExitCode();
	}
} // namespace leth
