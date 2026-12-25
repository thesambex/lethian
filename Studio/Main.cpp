#include <Windows.h>

#include "Project/ProjectDialog.hpp"
#include "GameFramework.hpp"

int WINAPI WinMain(HINSTANCE _In_ hInstance, HINSTANCE _In_opt_ hPrevInstance, LPSTR _In_ cmdLine, int _In_ cmdShow)
{
	GameFramework game({.majorVersion = 0, .minorVersion = 1, .versionPatch = 0, .name = "The Observer: Ethereal", .startScene = {}},
					   GetProjectArgument());
	if (!game.Initialize())
	{
		return EXIT_FAILURE;
	}

	return game.Run();
}
