#include <Windows.h>

#include "Project/Project.hpp"
#include "GameFramework.hpp"

int WINAPI WinMain(HINSTANCE _In_ hInstance, HINSTANCE _In_opt_ hPrevInstance, LPSTR _In_ cmdLine, int _In_ cmdShow)
{
	const auto project = OpenProject();
	if (!project)
		return EXIT_FAILURE;

	GameFramework game({.majorVersion = 0, .minorVersion = 1, .versionPatch = 0, .name = "The Observer: Ethereal"},
					   *project);
	if (!game.Initialize())
	{
		return EXIT_FAILURE;
	}

	return game.Run();
}
