#include "TiledLoader.hpp"

#include "../Filesystem/VirtualFileSystem.hpp"
#include "../Utils/Logger.hpp"

#include <stdexcept>
#include <string>
#include <utility>

#include <nlohmann/json.hpp>

namespace
{
	constexpr std::uint32_t kFlipHorizontal = 0x80000000;
	constexpr std::uint32_t kFlipVertical = 0x40000000;
	constexpr std::uint32_t kFlipDiagonal = 0x20000000;
	constexpr std::uint32_t kFlagsMask = 0xF0000000;
	constexpr std::string_view kCollisionProperty = "collision";

	std::string ResolvePath(std::string_view file, std::string_view relative)
	{
		const std::size_t end = file.rfind('/');
		std::string path(end == std::string_view::npos ? std::string_view() : file.substr(0, end + 1));
		path += relative;

		const auto normalized = leth::VirtualFileSystem::Normalize(path);
		if (!normalized)
			throw std::runtime_error("path is outside of the project: " + path);
		return *normalized;
	}

	nlohmann::json ReadJson(const leth::VirtualFileSystem &vfs, const std::string &path)
	{
		const auto file = vfs.Read(path);
		if (!file)
			throw std::runtime_error("failed to read " + path);
		return nlohmann::json::parse(file->GetText());
	}

	bool IsCollidable(const nlohmann::json &json)
	{
		if (!json.contains("properties"))
			return false;

		for (const auto &property : json.at("properties"))
		{
			if (property.at("name").get_ref<const std::string &>() == kCollisionProperty)
				return property.at("value").get<bool>();
		}
		return false;
	}

	leth::TileSet ReadTileSet(const leth::VirtualFileSystem &vfs, const std::string &path)
	{
		const auto json = ReadJson(vfs, path);

		leth::TileSet tileSet;
		tileSet.tileWidth = json.at("tilewidth").get<std::uint32_t>();
		tileSet.tileHeight = json.at("tileheight").get<std::uint32_t>();
		tileSet.columns = json.at("columns").get<std::uint32_t>();
		tileSet.tileCount = json.at("tilecount").get<std::uint32_t>();
		tileSet.margin = json.value("margin", 0u);
		tileSet.spacing = json.value("spacing", 0u);

		if (tileSet.tileWidth == 0 || tileSet.tileHeight == 0 || tileSet.columns == 0 || tileSet.tileCount == 0)
			throw std::runtime_error("invalid tileset dimensions");

		tileSet.imagePath = ResolvePath(path, json.at("image").get<std::string>());

		const std::uint64_t rows = (static_cast<std::uint64_t>(tileSet.tileCount) + tileSet.columns - 1) / tileSet.columns;
		const auto extent = [&](std::uint64_t count, std::uint64_t size) {
			return tileSet.margin + count * size + (count - 1) * tileSet.spacing;
		};
		if (extent(tileSet.columns, tileSet.tileWidth) > json.at("imagewidth").get<std::uint32_t>() ||
			extent(rows, tileSet.tileHeight) > json.at("imageheight").get<std::uint32_t>())
			throw std::runtime_error("tileset does not fit its image");

		tileSet.solidTiles.resize(tileSet.tileCount);
		if (json.contains("tiles"))
		{
			for (const auto &tile : json.at("tiles"))
				tileSet.solidTiles.at(tile.at("id").get<std::size_t>()) = IsCollidable(tile);
		}

		return tileSet;
	}

	leth::TileLayer ReadLayer(const nlohmann::json &json, std::uint32_t firstGid, std::uint32_t tileCount)
	{
		leth::TileLayer layer;
		layer.width = json.at("width").get<std::uint32_t>();
		layer.height = json.at("height").get<std::uint32_t>();
		layer.name = json.value("name", std::string());
		layer.opacity = json.value("opacity", 1.f);

		const auto &data = json.at("data");
		if (!data.is_array())
			throw std::runtime_error("only CSV layer data is supported");
		if (data.size() != static_cast<std::uint64_t>(layer.width) * layer.height)
			throw std::runtime_error("layer data does not match its size");

		layer.tiles.reserve(data.size());
		for (const auto &value : data)
		{
			const auto raw = value.get<std::uint32_t>();
			const std::uint32_t gid = raw & ~kFlagsMask;

			leth::Tile tile;
			if (gid != 0)
			{
				if (gid < firstGid || gid - firstGid >= tileCount)
					throw std::runtime_error("tile id out of range: " + std::to_string(gid));

				tile.id = gid - firstGid + 1;
				tile.isFlippedHorizontally = (raw & kFlipHorizontal) != 0;
				tile.isFlippedVertically = (raw & kFlipVertical) != 0;
				tile.isFlippedDiagonally = (raw & kFlipDiagonal) != 0;
			}
			layer.tiles.push_back(tile);
		}

		return layer;
	}

	leth::TileMap ReadMap(const leth::VirtualFileSystem &vfs, const std::string &path)
	{
		const auto json = ReadJson(vfs, path);

		if (json.value("orientation", std::string()) != "orthogonal")
			throw std::runtime_error("only orthogonal maps are supported");
		if (json.value("infinite", false))
			throw std::runtime_error("infinite maps are not supported");

		const auto &tileSets = json.at("tilesets");
		if (tileSets.size() != 1 || !tileSets[0].contains("source"))
			throw std::runtime_error("exactly one external tileset is required");

		leth::TileMap map;
		map.width = json.at("width").get<std::uint32_t>();
		map.height = json.at("height").get<std::uint32_t>();
		map.tileWidth = json.at("tilewidth").get<std::uint32_t>();
		map.tileHeight = json.at("tileheight").get<std::uint32_t>();
		if (map.width == 0 || map.height == 0 || map.tileWidth == 0 || map.tileHeight == 0)
			throw std::runtime_error("invalid map dimensions");

		map.tileSet = ReadTileSet(vfs, ResolvePath(path, tileSets[0].at("source").get<std::string>()));
		if (map.tileSet.tileWidth != map.tileWidth || map.tileSet.tileHeight != map.tileHeight)
			throw std::runtime_error("tileset and map tile sizes differ");

		const auto firstGid = tileSets[0].at("firstgid").get<std::uint32_t>();

		map.solidTiles.resize(static_cast<std::size_t>(map.width) * map.height);

		for (const auto &layer : json.at("layers"))
		{
			if (layer.value("type", std::string()) != "tilelayer")
			{
				LETH_CORE_WARN("[Tiled] Skipping unsupported layer: {}", layer.value("name", std::string()));
				continue;
			}

			leth::TileLayer tiles = ReadLayer(layer, firstGid, map.tileSet.tileCount);
			if (tiles.width != map.width || tiles.height != map.height)
				throw std::runtime_error("layer size does not match the map: " + tiles.name);

			const bool isLayerSolid = IsCollidable(layer);
			for (std::size_t i = 0; i < tiles.tiles.size(); ++i)
			{
				const std::uint32_t id = tiles.tiles[i].id;
				if (id != 0 && (isLayerSolid || map.tileSet.solidTiles[id - 1]))
					map.solidTiles[i] = true;
			}

			if (layer.value("visible", true))
				map.layers.push_back(std::move(tiles));
		}

		return map;
	}
} // namespace

namespace leth
{
	std::optional<TileMap> TiledLoader::Load(const VirtualFileSystem &vfs, std::string_view path)
	{
		try
		{
			auto map = ReadMap(vfs, ResolvePath({}, path));
			LETH_CORE_INFO("[Tiled] Loaded {}: {}x{} tiles, {} layer(s).", path, map.width,
						   map.height, map.layers.size());
			return map;
		}
		catch (const std::exception &error)
		{
			LETH_CORE_ERROR("[Tiled] Failed to load {}: {}", path, error.what());
			return std::nullopt;
		}
	}
} // namespace leth
