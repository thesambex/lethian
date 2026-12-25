#pragma once

#include <filesystem>
#include <optional>

#include "../Scene/2D/Tiles.hpp"

namespace leth
{
	class LETH_CORE_API TiledLoader
	{
	public:
		[[nodiscard]] static std::optional<TileMap> Load(const std::filesystem::path &path);
	};
} // namespace leth
