#include <Windows.h>

#include <Lethian/Core/Engine/GameMetaLoader.hpp>
#include <Lethian/Core/Filesystem/PakSource.hpp>
#include <Lethian/Core/Utils/Logger.hpp>
#include <Lethian/Platforms/Windows/WindowsStorage.hpp>

#include <utility>

#include "GameRuntime.hpp"

constexpr const char *PackageName = "data.pak";

static int Fail(const wchar_t *message)
{
	MessageBoxW(nullptr, message, L"Lethian", MB_OK | MB_ICONERROR);
	return EXIT_FAILURE;
}

int WINAPI WinMain(HINSTANCE _In_ hInstance, HINSTANCE _In_opt_ hPrevInstance, LPSTR _In_ cmdLine, int _In_ cmdShow)
{
	leth::Logger::Initialize();

	auto assets = leth::PakSource::Create(leth::WindowsStorage().OpenPackage(PackageName));
	if (!assets)
		return Fail(L"data.pak is missing or damaged.");

	const auto meta = leth::GameMetaLoader::Load(*assets);
	if (!meta)
		return Fail(L"data.pak has no valid game information. Cook the assets again.");

	GameRuntime game(*meta, std::move(assets));
	if (!game.Initialize())
		return Fail(L"The game could not be started. Check that the graphics driver is up to date.");

	return game.Run();
}
