#include <Lethian/Platforms/Windows/Window.hpp>
#include <Lethian/Platforms/Vulkan/RHIDriver.hpp>
#include <Lethian/Core/Utils/Logger.hpp>

#include <filesystem>
#include <fstream>

#include <nlohmann/json.hpp>

#include "Presentation/StudioWindow.hpp"
#include "Project/ProjectSession.hpp"
#include "GameFramework.hpp"

GameFramework::GameFramework(const leth::GameMeta &meta, const std::optional<std::filesystem::path> &projectPath)
	: leth::AEngineFramework(meta), m_StartupProject(projectPath), m_Session(std::make_unique<ProjectSession>(vfs))
{
	leth::Logger::Initialize();

	RegisterAssets();

	auto window = std::make_unique<leth::Window>("Lethian Studio");
	auto driver = std::make_unique<leth::VkRHIDriver>(window.get(), vfs, leth::VkRHIMode::Editor);

	m_MainWindow = std::make_unique<StudioWindow>(*window, *driver, vfs, input, *m_Session);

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
