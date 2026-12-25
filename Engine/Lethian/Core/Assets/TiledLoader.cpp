#include "TiledLoader.hpp"

#include "../Utils/FileSystem.hpp"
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

	std::filesystem::path ToPath(const std::string &utf8)
	{
		return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
	}

	nlohmann::json ReadJson(const std::filesystem::path &path)
	{
		const auto data = leth::FileSystem::ReadBinary(path);
		if (!data)
			throw std::runtime_error("failed to read " + path.string());

		const auto *text = reinterpret_cast<const char *>(data->data());
		return nlohmann::json::parse(text, text + data->size());
	}

	std::filesystem::path ResolveImage(const std::filesystem::path &directory, const std::string &source)
	{
		const std::filesystem::path relative = ToPath(source);
		const std::filesystem::path expected = directory / relative;

		std::error_code error;
		if (std::filesystem::exists(expected, error))
			return expected;

		const std::filesystem::path sibling = directory / relative.filename();
		LETH_CORE_WARN("[Tiled] Image {} not found, trying {}.", expected.string(), sibling.string());
		return sibling;
	}

	leth::TileSet ReadTileSet(const std::filesystem::path &path)
	{
		const auto json = ReadJson(path);

		leth::TileSet tileSet;
		tileSet.tileWidth = json.at("tilewidth").get<std::uint32_t>();
		tileSet.tileHeight = json.at("tileheight").get<std::uint32_t>();
		tileSet.columns = json.at("columns").get<std::uint32_t>();
		tileSet.tileCount = json.at("tilecount").get<std::uint32_t>();
		tileSet.margin = json.value("margin", 0u);
		tileSet.spacing = json.value("spacing", 0u);

		if (tileSet.tileWidth == 0 || tileSet.tileHeight == 0 || tileSet.columns == 0 || tileSet.tileCount == 0)
			throw std::runtime_error("invalid tileset dimensions");

		tileSet.imagePath = ResolveImage(path.parent_path(), json.at("image").get<std::string>());

		const std::uint64_t rows = (static_cast<std::uint64_t>(tileSet.tileCount) + tileSet.columns - 1) / tileSet.columns;
		const auto extent = [&](std::uint64_t count, std::uint64_t size) {
			return tileSet.margin + count * size + (count - 1) * tileSet.spacing;
		};
		if (extent(tileSet.columns, tileSet.tileWidth) > json.at("imagewidth").get<std::uint32_t>() ||
			extent(rows, tileSet.tileHeight) > json.at("imageheight").get<std::uint32_t>())
			throw std::runtime_error("tileset does not fit its image");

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

	leth::TileMap ReadMap(const std::filesystem::path &path)
	{
		const auto json = ReadJson(path);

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

		map.tileSet = ReadTileSet(path.parent_path() / ToPath(tileSets[0].at("source").get<std::string>()));
		if (map.tileSet.tileWidth != map.tileWidth || map.tileSet.tileHeight != map.tileHeight)
			throw std::runtime_error("tileset and map tile sizes differ");

		const auto firstGid = tileSets[0].at("firstgid").get<std::uint32_t>();

		for (const auto &layer : json.at("layers"))
		{
			if (!layer.value("visible", true))
				continue;

			if (layer.value("type", std::string()) != "tilelayer")
			{
				LETH_CORE_WARN("[Tiled] Skipping unsupported layer: {}", layer.value("name", std::string()));
				continue;
			}

			map.layers.push_back(ReadLayer(layer, firstGid, map.tileSet.tileCount));
		}

		return map;
	}
} // namespace

namespace leth
{
	std::optional<TileMap> TiledLoader::Load(const std::filesystem::path &path)
	{
		try
		{
			auto map = ReadMap(path);
			LETH_CORE_INFO("[Tiled] Loaded {}: {}x{} tiles, {} layer(s).", path.filename().string(), map.width,
						   map.height, map.layers.size());
			return map;
		}
		catch (const std::exception &error)
		{
			LETH_CORE_ERROR("[Tiled] Failed to load {}: {}", path.string(), error.what());
			return std::nullopt;
		}
	}
} // namespace leth
