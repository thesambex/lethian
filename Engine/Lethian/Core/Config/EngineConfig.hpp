#pragma once

#include <cstdint>
#include <string>

#include "../CoreApi.hpp"

namespace leth
{
	class ConfigProvider;

	struct WindowConfig
	{
		std::string title = "Lethian";
		int width = 1280;
		int height = 720;
		bool isMaximized = true;
		bool isFullscreen = false;
	};

	struct GraphicsConfig
	{
		bool isVsyncEnabled = true;
		std::uint32_t imageCount = 3;
	};

	struct LETH_CORE_API EngineConfig
	{
		WindowConfig window;
		GraphicsConfig graphics;

		[[nodiscard]] static EngineConfig Read(const ConfigProvider &provider);
	};
} // namespace leth
