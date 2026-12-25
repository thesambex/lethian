#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "../Scene/2D/Tiles.hpp"

namespace leth
{
	class VirtualFileSystem;

	class LETH_CORE_API TileAssets
	{
	public:
		static constexpr std::string_view TileSetExtension = ".tileset";
		static constexpr std::string_view TileMapExtension = ".tilemap";

		[[nodiscard]] static std::optional<TileSet> LoadTileSet(const VirtualFileSystem &vfs, std::string_view path);
		[[nodiscard]] static std::optional<TileMap> LoadTileMap(const VirtualFileSystem &vfs, std::string_view path);

		[[nodiscard]] static std::optional<TileSet> ReadTileSet(std::string_view path, std::string_view text);
		[[nodiscard]] static std::optional<TileMap> ReadTileMap(std::string_view path, std::string_view text);

		[[nodiscard]] static std::string WriteTileSet(const TileSet &tileSet);
		[[nodiscard]] static std::string WriteTileMap(const TileMap &map);
	};
} // namespace leth
