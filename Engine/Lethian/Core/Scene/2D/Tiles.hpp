#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "../../Assets/TextureSources.hpp"
#include "../../CoreApi.hpp"
#include "../../Math/Rect2D.hpp"

namespace leth
{
	struct LETH_CORE_API Tile
	{
		std::uint32_t id = 0;

		bool isFlippedHorizontally = false;
		bool isFlippedVertically = false;
		bool isFlippedDiagonally = false;

		bool operator==(const Tile &) const = default;
	};

	[[nodiscard]] LETH_CORE_API std::uint32_t PackTile(const Tile &tile);
	[[nodiscard]] LETH_CORE_API Tile UnpackTile(std::uint32_t value);

	struct LETH_CORE_API SpriteClip
	{
		std::string name;
		std::uint32_t first = 0;
		std::uint32_t count = 1;
		float framesPerSecond = 8.f;
		bool isLooping = true;

		[[nodiscard]] std::uint32_t GetFrame(float time) const;
	};

	struct LETH_CORE_API TileSet
	{
		std::string path;
		TextureSources sources;

		std::uint32_t tileWidth = 0;
		std::uint32_t tileHeight = 0;
		std::uint32_t columns = 0;
		std::uint32_t tileCount = 0;
		std::uint32_t margin = 0;
		std::uint32_t spacing = 0;

		std::map<std::uint32_t, std::vector<Rect2D>> colliders;
		std::vector<SpriteClip> clips;

		[[nodiscard]] Rect2D GetTileRect(std::uint32_t index) const;
		[[nodiscard]] bool IsSolid(std::uint32_t index) const;
		[[nodiscard]] const SpriteClip *FindClip(std::string_view name) const;

		void SetSolid(std::uint32_t index, bool isSolid);
		void FitGrid(Vector2 imageSize);
	};

	struct LETH_CORE_API TileLayer
	{
		std::string name;
		std::uint32_t width = 0;
		std::uint32_t height = 0;
		std::uint32_t tileSet = 0;
		int depth = 0;
		float opacity = 1.f;
		bool isVisible = true;
		bool isSolid = false;
		std::vector<Tile> tiles;
	};

	struct LETH_CORE_API TileMap
	{
		static constexpr std::uint32_t MaxSize = 4096;

		std::string path;
		std::uint32_t width = 0;
		std::uint32_t height = 0;
		std::uint32_t tileWidth = 0;
		std::uint32_t tileHeight = 0;
		std::vector<std::shared_ptr<TileSet>> tileSets;
		std::vector<TileLayer> layers;
		std::vector<bool> solidTiles;

		[[nodiscard]] const TileSet *GetTileSet(const TileLayer &layer) const;
		[[nodiscard]] std::vector<Rect2D> GetColliders() const;

		void AddLayer(std::string name, std::uint32_t tileSet);
		void Resize(std::uint32_t newWidth, std::uint32_t newHeight, std::uint32_t offsetX = 0,
					std::uint32_t offsetY = 0);
	};
} // namespace leth
