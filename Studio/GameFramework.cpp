#include <Lethian/Platforms/Windows/Window.hpp>
#include <Lethian/Platforms/Windows/WindowsStorage.hpp>
#include <Lethian/Platforms/Vulkan/RHIDriver.hpp>
#include <Lethian/Core/Utils/Logger.hpp>

#include <filesystem>
#include <fstream>

#include <nlohmann/json.hpp>

#include "Presentation/StudioWindow.hpp"
#include "GameFramework.hpp"

GameFramework::GameFramework(const leth::GameMeta &meta, const std::filesystem::path &projectDir)
	: leth::AEngineFramework(meta), m_DataDir(projectDir / "data")
{
	leth::Logger::Initialize();

	RegisterAssets();

	auto window = std::make_unique<leth::Window>("Lethian Studio");
	auto driver = std::make_unique<leth::VkRHIDriver>(window.get(), vfs);

	m_MainWindow = std::make_unique<StudioWindow>(*window, *driver, m_DataDir);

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
	if (!vfs.Mount(leth::WindowsStorage().OpenDirectory(m_DataDir)))
		LETH_LOG_CRITICAL("[Studio] Failed to map the project data folder.");
}
