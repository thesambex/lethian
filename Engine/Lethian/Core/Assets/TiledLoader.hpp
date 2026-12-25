#pragma once

#include <optional>
#include <string_view>

#include "../Scene/2D/Tiles.hpp"

namespace leth
{
	class VirtualFileSystem;

	class LETH_CORE_API TiledLoader
	{
	public:
		[[nodiscard]] static std::optional<TileSet> LoadTileSet(const VirtualFileSystem &vfs, std::string_view path);
		[[nodiscard]] static std::optional<TileMap> Load(const VirtualFileSystem &vfs, std::string_view path);
	};
} // namespace leth
