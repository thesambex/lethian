#include "TargetPlatform.hpp"

#include <algorithm>

namespace
{
	constexpr std::array<std::string_view, kTargetPlatforms.size()> kNames = {"windows", "android", "ios"};
}

std::string_view GetPlatformName(TargetPlatform platform)
{
	return kNames[static_cast<std::size_t>(platform)];
}

std::optional<TargetPlatform> FindPlatform(std::string_view name)
{
	const auto platform = std::ranges::find(kNames, name);
	if (platform == kNames.end())
		return std::nullopt;
	return static_cast<TargetPlatform>(platform - kNames.begin());
}
