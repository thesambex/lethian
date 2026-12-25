#include <Lethian/Platforms/Vulkan/RHIDriver.hpp>
#include <Lethian/Platforms/Windows/Window.hpp>

#include <utility>

#include "GameRuntime.hpp"

GameRuntime::GameRuntime(const leth::GameMeta &meta, std::unique_ptr<leth::IFileSource> assets)
	: leth::AEngineFramework(meta)
{
	vfs.Mount(std::move(assets));

	display = std::make_unique<leth::Window>(meta.name);
	rhi = std::make_unique<leth::VkRHIDriver>(display.get(), vfs, leth::VkRHIMode::Game);
}

GameRuntime::~GameRuntime() = default;

void GameRuntime::OnStart()
{
}

void GameRuntime::OnUpdate()
{
}

void GameRuntime::OnShutdown()
{
}
