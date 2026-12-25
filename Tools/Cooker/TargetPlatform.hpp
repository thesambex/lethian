#pragma once

#include <array>
#include <optional>
#include <string_view>

enum class TargetPlatform
{
	Windows,
	Android,
	Ios
};

inline constexpr std::array kTargetPlatforms = {TargetPlatform::Windows, TargetPlatform::Android, TargetPlatform::Ios};

[[nodiscard]] std::string_view GetPlatformName(TargetPlatform platform);
[[nodiscard]] std::optional<TargetPlatform> FindPlatform(std::string_view name);
