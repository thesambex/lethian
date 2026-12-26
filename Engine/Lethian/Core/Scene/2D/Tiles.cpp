#include "Tiles.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
	constexpr std::uint32_t kFlipHorizontal = 0x80000000;
	constexpr std::uint32_t kFlipVertical = 0x40000000;
	constexpr std::uint32_t kFlipDiagonal = 0x20000000;
	constexpr std::uint32_t kFlagsMask = 0xF0000000;

	Rect2D PlaceCollider(const Rect2D &collider, const leth::Tile &tile, const leth::TileSet &tileSet,
						 const Rect2D &cell)
	{
		const auto tileWidth = static_cast<float>(tileSet.tileWidth);
		const auto tileHeight = static_cast<float>(tileSet.tileHeight);

		float left = collider.position.x / tileWidth;
		float top = collider.position.y / tileHeight;
		float width = collider.size.x / tileWidth;
		float height = collider.size.y / tileHeight;

		if (tile.isFlippedDiagonally)
		{
			std::swap(left, top);
			std::swap(width, height);
		}
		if (tile.isFlippedHorizontally)
			left = 1.f - left - width;
		if (tile.isFlippedVertically)
			top = 1.f - top - height;

		return {.position = {cell.position.x + left * cell.size.x, cell.position.y + top * cell.size.y},
				.size = {width * cell.size.x, height * cell.size.y}};
	}

	template <typename T>
	std::vector<T> ResizeGrid(const std::vector<T> &source, std::uint32_t width, std::uint32_t height,
							  std::uint32_t newWidth, std::uint32_t newHeight, std::uint32_t offsetX,
							  std::uint32_t offsetY)
	{
		std::vector<T> result(static_cast<std::size_t>(newWidth) * newHeight);
		for (std::uint32_t y = 0; y < height && y + offsetY < newHeight; ++y)
		{
			for (std::uint32_t x = 0; x < width && x + offsetX < newWidth; ++x)
				result[static_cast<std::size_t>(y + offsetY) * newWidth + x + offsetX] =
					source[static_cast<std::size_t>(y) * width + x];
		}
		return result;
	}
} // namespace

namespace leth
{
	std::uint32_t PackTile(const Tile &tile)
	{
		return tile.id | (tile.isFlippedHorizontally ? kFlipHorizontal : 0) |
			   (tile.isFlippedVertically ? kFlipVertical : 0) | (tile.isFlippedDiagonally ? kFlipDiagonal : 0);
	}

	Tile UnpackTile(std::uint32_t value)
	{
		const std::uint32_t id = value & ~kFlagsMask;
		if (id == 0)
			return {};

		return {.id = id,
				.isFlippedHorizontally = (value & kFlipHorizontal) != 0,
				.isFlippedVertically = (value & kFlipVertical) != 0,
				.isFlippedDiagonally = (value & kFlipDiagonal) != 0};
	}

	std::uint32_t SpriteClip::GetFrame(float time) const
	{
		if (count <= 1 || framesPerSecond <= 0.f || time <= 0.f)
			return first;

		const auto frame = static_cast<std::uint64_t>(time * framesPerSecond);
		return first + static_cast<std::uint32_t>(isLooping ? frame % count
															: std::min<std::uint64_t>(frame, count - 1));
	}

	Rect2D TileSet::GetTileRect(std::uint32_t index) const
	{
		if (index >= tileCount || columns == 0)
			return {};

		return {.position = {static_cast<float>(margin + index % columns * (tileWidth + spacing)),
							 static_cast<float>(margin + index / columns * (tileHeight + spacing))},
				.size = {static_cast<float>(tileWidth), static_cast<float>(tileHeight)}};
	}

	bool TileSet::IsSolid(std::uint32_t index) const
	{
		const auto entry = colliders.find(index);
		if (entry == colliders.end())
			return false;

		return std::ranges::any_of(entry->second, [this](const Rect2D &rect) {
			return rect.position.x <= 0.f && rect.position.y <= 0.f &&
				   rect.position.x + rect.size.x >= static_cast<float>(tileWidth) &&
				   rect.position.y + rect.size.y >= static_cast<float>(tileHeight);
		});
	}

	const SpriteClip *TileSet::FindClip(std::string_view name) const
	{
		const auto clip = std::ranges::find(clips, name, &SpriteClip::name);
		return clip != clips.end() ? &*clip : nullptr;
	}

	void TileSet::SetSolid(std::uint32_t index, bool isSolid)
	{
		colliders.erase(index);
		if (isSolid)
			colliders[index].push_back(
				{.position = {0.f, 0.f}, .size = {static_cast<float>(tileWidth), static_cast<float>(tileHeight)}});
	}

	void TileSet::FitGrid(Vector2 imageSize)
	{
		const auto count = [this](float size, std::uint32_t tileSize) -> std::uint32_t {
			const std::uint64_t length = static_cast<std::uint64_t>(std::max(size, 0.f)) + spacing;
			const std::uint64_t step = static_cast<std::uint64_t>(tileSize) + spacing;
			return tileSize == 0 || length < margin + step ? 0 : static_cast<std::uint32_t>((length - margin) / step);
		};

		columns = count(imageSize.x, tileWidth);
		tileCount = columns * count(imageSize.y, tileHeight);
	}

	const TileSet *TileMap::GetTileSet(const TileLayer &layer) const
	{
		return layer.tileSet < tileSets.size() ? tileSets[layer.tileSet].get() : nullptr;
	}

	std::vector<Rect2D> TileMap::GetColliders() const
	{
		std::vector<bool> pending = solidTiles;
		pending.resize(static_cast<std::size_t>(width) * height);

		const auto getCell = [this](std::uint32_t x, std::uint32_t y, std::uint32_t endX, std::uint32_t endY) {
			return Rect2D{.position = {static_cast<float>(x * tileWidth), static_cast<float>(y * tileHeight)},
						  .size = {static_cast<float>((endX - x) * tileWidth),
								   static_cast<float>((endY - y) * tileHeight)}};
		};

		for (const TileLayer &layer : layers)
		{
			const TileSet *tileSet = GetTileSet(layer);
			if (!layer.isSolid && (!tileSet || tileSet->colliders.empty()))
				continue;

			for (std::size_t i = 0; i < layer.tiles.size(); ++i)
			{
				const std::uint32_t id = layer.tiles[i].id;
				if (id != 0 && (layer.isSolid || tileSet->IsSolid(id - 1)))
					pending[i] = true;
			}
		}

		std::vector<Rect2D> result;
		for (const TileLayer &layer : layers)
		{
			const TileSet *tileSet = GetTileSet(layer);
			if (!tileSet || tileSet->colliders.empty() || tileSet->tileWidth == 0 || tileSet->tileHeight == 0)
				continue;

			for (std::size_t i = 0; i < layer.tiles.size(); ++i)
			{
				const Tile &tile = layer.tiles[i];
				if (tile.id == 0 || pending[i])
					continue;

				const auto colliders = tileSet->colliders.find(tile.id - 1);
				if (colliders == tileSet->colliders.end())
					continue;

				const auto x = static_cast<std::uint32_t>(i % width);
				const auto y = static_cast<std::uint32_t>(i / width);
				for (const Rect2D &collider : colliders->second)
				{
					if (!collider.IsEmpty())
						result.push_back(PlaceCollider(collider, tile, *tileSet, getCell(x, y, x + 1, y + 1)));
				}
			}
		}

		const auto isPending = [&](std::uint32_t x, std::uint32_t y) {
			return pending[static_cast<std::size_t>(y) * width + x];
		};

		for (std::uint32_t y = 0; y < height; ++y)
		{
			for (std::uint32_t x = 0; x < width; ++x)
			{
				if (!isPending(x, y))
					continue;

				std::uint32_t endX = x + 1;
				while (endX < width && isPending(endX, y))
					++endX;

				const auto isRowPending = [&](std::uint32_t row) {
					for (std::uint32_t column = x; column < endX; ++column)
					{
						if (!isPending(column, row))
							return false;
					}
					return true;
				};

				std::uint32_t endY = y + 1;
				while (endY < height && isRowPending(endY))
					++endY;

				for (std::uint32_t row = y; row < endY; ++row)
				{
					for (std::uint32_t column = x; column < endX; ++column)
						pending[static_cast<std::size_t>(row) * width + column] = false;
				}

				result.push_back(getCell(x, y, endX, endY));
			}
		}

		return result;
	}

	void TileMap::AddLayer(std::string name, std::uint32_t tileSet)
	{
		TileLayer layer{.name = std::move(name), .width = width, .height = height, .tileSet = tileSet};
		layer.tiles.resize(static_cast<std::size_t>(width) * height);
		layers.push_back(std::move(layer));
	}

	void TileMap::Resize(std::uint32_t newWidth, std::uint32_t newHeight, std::uint32_t offsetX,
						 std::uint32_t offsetY)
	{
		for (TileLayer &layer : layers)
		{
			layer.tiles = ResizeGrid(layer.tiles, width, height, newWidth, newHeight, offsetX, offsetY);
			layer.width = newWidth;
			layer.height = newHeight;
		}

		solidTiles.resize(static_cast<std::size_t>(width) * height);
		solidTiles = ResizeGrid(solidTiles, width, height, newWidth, newHeight, offsetX, offsetY);
		width = newWidth;
		height = newHeight;
	}
} // namespace leth
