#include <Lethian/Platforms/Windows/Window.hpp>
#include <Lethian/Platforms/Vulkan/RHIDriver.hpp>
#include <Lethian/Core/Utils/Logger.hpp>

#include <filesystem>
#include <fstream>

#include <nlohmann/json.hpp>

#include "GameFramework.hpp"

GameFramework::GameFramework(const leth::GameMeta &meta) : leth::AEngineFramework(meta)
{
	leth::Logger::Initialize();

	RegisterAssets();

	display = std::make_unique<leth::Window>("Lethian Studio");
	rhi = std::make_unique<leth::VkRHIDriver>(display.get());
}

GameFramework::~GameFramework()
{
}

void GameFramework::OnStart()
{
}

void GameFramework::OnUpdate()
{
}

void GameFramework::OnShutdown()
{
}

void GameFramework::RegisterAssets()
{

}
