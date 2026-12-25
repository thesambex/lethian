#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "../../Assets/Image.hpp"
#include "../../CoreApi.hpp"

namespace leth
{
	struct LETH_CORE_API Tile
	{
		std::uint32_t id = 0;

		bool isFlippedHorizontally = false;
		bool isFlippedVertically = false;
		bool isFlippedDiagonally = false;
	};

	struct LETH_CORE_API TileLayer
	{
		std::uint32_t width = 0;
		std::uint32_t height = 0;
		float opacity = 1.f;
		std::string name;
		std::vector<Tile> tiles;
	};

	struct LETH_CORE_API TileSet
	{
		std::uint32_t tileWidth = 0;
		std::uint32_t tileHeight = 0;
		std::uint32_t columns = 0;
		std::uint32_t tileCount = 0;
		std::uint32_t margin = 0;
		std::uint32_t spacing = 0;
		std::string imagePath;
		std::vector<bool> solidTiles;
		Image image;
	};

	struct LETH_CORE_API TileMap
	{
		std::uint32_t width = 0;
		std::uint32_t height = 0;
		std::uint32_t tileWidth = 0;
		std::uint32_t tileHeight = 0;
		TileSet tileSet;
		std::vector<TileLayer> layers;
		std::vector<bool> solidTiles;
	};
} // namespace leth
