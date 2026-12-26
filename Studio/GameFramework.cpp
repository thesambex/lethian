#include <Lethian/Platforms/Windows/Window.hpp>
#include <Lethian/Platforms/Vulkan/RHIDriver.hpp>
#include <Lethian/Core/Config/EngineConfig.hpp>
#include <Lethian/Core/Utils/Logger.hpp>

#include <filesystem>
#include <fstream>
#include <utility>

#include <nlohmann/json.hpp>

#include "Editor/LogSink.hpp"
#include "Presentation/StudioWindow.hpp"
#include "Project/ProjectSession.hpp"
#include "GameFramework.hpp"

GameFramework::GameFramework(const leth::GameMeta &meta, leth::ConfigProvider provider,
							 const std::optional<std::filesystem::path> &projectPath)
	: leth::AEngineFramework(meta, std::move(provider)), m_StartupProject(projectPath),
	  m_Session(std::make_unique<ProjectSession>(vfs))
{
	const auto logSink = std::make_shared<LogSink>();
	leth::Logger::Initialize({logSink});

	config.Load();
	const auto settings = leth::EngineConfig::Read(config);

	RegisterAssets();

	auto window = std::make_unique<leth::Window>(settings.window);
	auto driver = std::make_unique<leth::VkRHIDriver>(window.get(), vfs, leth::VkRHIMode::Editor, settings.graphics);

	m_MainWindow = std::make_unique<StudioWindow>(*window, *driver, vfs, input, *m_Session, logSink);

	display = std::move(window);
	rhi = std::move(driver);
}

GameFramework::~GameFramework()
{
}

void GameFramework::OnStart()
{
	if (!m_MainWindow->Initialize())
		LETH_LOG_CRITICAL("[Studio] Editor interface is unavailable.");
}

void GameFramework::OnUpdate()
{
	m_MainWindow->Present();
}

void GameFramework::OnShutdown()
{
}

void GameFramework::RegisterAssets()
{
	if (m_StartupProject)
		m_Session->Open(*m_StartupProject);
}
