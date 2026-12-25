#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <Lethian/Core/Scene/2D/Tiles.hpp>

struct TileBrush
{
	std::string tileSet;
	std::uint32_t width = 0;
	std::uint32_t height = 0;
	std::vector<leth::Tile> tiles;

	[[nodiscard]] bool IsEmpty() const
	{
		return tiles.empty();
	}

	[[nodiscard]] const leth::Tile &Get(int x, int y) const
	{
		const auto wrap = [](int value, std::uint32_t size) {
			const int count = static_cast<int>(size);
			return static_cast<std::size_t>((value % count + count) % count);
		};
		return tiles[wrap(y, height) * width + wrap(x, width)];
	}

	void FlipHorizontally()
	{
		const std::vector<leth::Tile> source = tiles;
		for (std::size_t i = 0; i < tiles.size(); ++i)
		{
			tiles[i] = source[i / width * width + (width - 1 - i % width)];
			tiles[i].isFlippedHorizontally = tiles[i].id != 0 && !tiles[i].isFlippedHorizontally;
		}
	}

	void FlipVertically()
	{
		const std::vector<leth::Tile> source = tiles;
		for (std::size_t i = 0; i < tiles.size(); ++i)
		{
			tiles[i] = source[(height - 1 - i / width) * width + i % width];
			tiles[i].isFlippedVertically = tiles[i].id != 0 && !tiles[i].isFlippedVertically;
		}
	}
};
