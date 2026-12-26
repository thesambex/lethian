#include <Windows.h>

#include <memory>
#include <utility>

#include <Lethian/Core/Config/FileConfigSource.hpp>
#include <Lethian/Core/Utils/FileSystem.hpp>

#include "Project/ProjectDialog.hpp"
#include "GameFramework.hpp"

int WINAPI WinMain(HINSTANCE _In_ hInstance, HINSTANCE _In_opt_ hPrevInstance, LPSTR _In_ cmdLine, int _In_ cmdShow)
{
	leth::ConfigProvider config;
	config.AddSource(std::make_unique<leth::FileConfigSource>(leth::FileSystem::GetExecutableDir() /
															  leth::FileConfigSource::FileName));

	GameFramework game({.majorVersion = 0, .minorVersion = 1, .versionPatch = 0, .name = "2026.1.0", .startScene = {}},
					   std::move(config), GetProjectArgument());
	if (!game.Initialize())
	{
		return EXIT_FAILURE;
	}

	return game.Run();
}
