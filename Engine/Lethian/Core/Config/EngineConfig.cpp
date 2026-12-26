#include "EngineConfig.hpp"

#include "ConfigProvider.hpp"

namespace
{
	constexpr std::int64_t kMaxWindowSize = 16384;
	constexpr std::int64_t kMinImageCount = 2;
	constexpr std::int64_t kMaxImageCount = 8;
} // namespace

namespace leth
{
	EngineConfig EngineConfig::Read(const ConfigProvider &provider)
	{
		const EngineConfig defaults;

		return {.window = {.title = provider.GetString("window.title", defaults.window.title),
						   .width = static_cast<int>(
							   provider.GetInt("window.width", defaults.window.width, 1, kMaxWindowSize)),
						   .height = static_cast<int>(
							   provider.GetInt("window.height", defaults.window.height, 1, kMaxWindowSize)),
						   .isMaximized = provider.GetBool("window.maximized", defaults.window.isMaximized),
						   .isFullscreen = provider.GetBool("window.fullscreen", defaults.window.isFullscreen)},
				.graphics = {.isVsyncEnabled = provider.GetBool("graphics.vsync", defaults.graphics.isVsyncEnabled),
							 .imageCount = static_cast<std::uint32_t>(
								 provider.GetInt("graphics.imageCount", defaults.graphics.imageCount, kMinImageCount,
												 kMaxImageCount))}};
	}
} // namespace leth
