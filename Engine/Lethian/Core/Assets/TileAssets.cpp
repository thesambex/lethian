#include "TileAssets.hpp"

#include "../Filesystem/VirtualFileSystem.hpp"
#include "../Utils/Logger.hpp"
#include "JsonText.hpp"
#include "TiledLoader.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <stdexcept>
#include <utility>

namespace
{
	using Json = nlohmann::json;
	using OrderedJson = nlohmann::ordered_json;

	constexpr std::uint32_t kMaxMapSize = 4096;

	std::array<std::uint32_t, 2> ReadSize(const Json &json, const char *key)
	{
		const auto size = json.at(key).get<std::array<std::uint32_t, 2>>();
		if (size[0] == 0 || size[1] == 0)
			throw std::runtime_error(std::string("\"") + key + "\" must be greater than zero");
		return size;
	}

	leth::TileSet ParseTileSet(std::string_view path, std::string_view text)
	{
		const Json json = Json::parse(text);
		const auto tileSize = ReadSize(json, "tileSize");

		leth::TileSet tileSet;
		tileSet.path = path;
		tileSet.tileWidth = tileSize[0];
		tileSet.tileHeight = tileSize[1];
		tileSet.margin = json.value("margin", 0u);
		tileSet.spacing = json.value("spacing", 0u);
		tileSet.columns = json.value("columns", 0u);
		tileSet.tileCount = json.value("count", 0u);

		if (json.contains("sources"))
		{
			for (const leth::TextureSlotInfo &slot : leth::kTextureSlots)
				tileSet.sources.*slot.path = json.at("sources").value(slot.name, std::string());
		}

		if (json.contains("colliders"))
		{
			for (const auto &[key, rects] : json.at("colliders").items())
			{
				std::uint32_t index = 0;
				const auto [end, error] = std::from_chars(key.data(), key.data() + key.size(), index);
				if (error != std::errc() || end != key.data() + key.size())
					throw std::runtime_error("invalid tile index \"" + key + "\"");

				for (const auto &rect : rects.get<std::vector<std::array<float, 4>>>())
					tileSet.colliders[index].push_back(
						{.position = {rect[0], rect[1]}, .size = {rect[2], rect[3]}});
			}
		}

		if (json.contains("clips"))
		{
			for (const Json &clip : json.at("clips"))
				tileSet.clips.push_back({.name = clip.at("name").get<std::string>(),
										 .first = clip.value("first", 0u),
										 .count = std::max(clip.value("count", 1u), 1u),
										 .framesPerSecond = clip.value("fps", 8.f),
										 .isLooping = clip.value("loop", true)});
		}

		return tileSet;
	}

	std::vector<leth::Tile> ParseTiles(const Json &rows, std::uint32_t width, std::uint32_t height)
	{
		if (rows.size() != height)
			throw std::runtime_error("layer data does not match the map height");

		std::vector<leth::Tile> tiles;
		tiles.reserve(static_cast<std::size_t>(width) * height);

		for (const Json &row : rows)
		{
			const auto &text = row.get_ref<const std::string &>();
			const char *current = text.data();
			const char *end = current + text.size();

			for (std::uint32_t x = 0; x < width; ++x)
			{
				std::uint32_t value = 0;
				const auto [next, error] = std::from_chars(current, end, value);
				const bool isLast = x + 1 == width;
				if (error != std::errc() || (isLast ? next != end : next == end || *next != ','))
					throw std::runtime_error("layer data does not match the map width");

				tiles.push_back(leth::UnpackTile(value));
				current = isLast ? next : next + 1;
			}
		}

		return tiles;
	}

	leth::TileMap ParseTileMap(std::string_view path, std::string_view text)
	{
		const Json json = Json::parse(text);
		const auto size = ReadSize(json, "size");
		const auto tileSize = ReadSize(json, "tileSize");
		if (size[0] > kMaxMapSize || size[1] > kMaxMapSize)
			throw std::runtime_error("the map is larger than " + std::to_string(kMaxMapSize) + " tiles");

		leth::TileMap map;
		map.path = path;
		map.width = size[0];
		map.height = size[1];
		map.tileWidth = tileSize[0];
		map.tileHeight = tileSize[1];
		map.solidTiles.resize(static_cast<std::size_t>(map.width) * map.height);

		for (const auto &tileSet : json.value("tilesets", std::vector<std::string>()))
		{
			map.tileSets.push_back(std::make_shared<leth::TileSet>());
			map.tileSets.back()->path = tileSet;
		}

		if (json.contains("layers"))
		{
			for (const Json &layer : json.at("layers"))
				map.layers.push_back({.name = layer.value("name", std::string()),
									  .width = map.width,
									  .height = map.height,
									  .tileSet = layer.value("tileset", 0u),
									  .depth = layer.value("depth", 0),
									  .opacity = layer.value("opacity", 1.f),
									  .isVisible = layer.value("visible", true),
									  .isSolid = layer.value("solid", false),
									  .tiles = ParseTiles(layer.at("tiles"), map.width, map.height)});
		}

		if (json.contains("collision"))
		{
			const auto rows = json.at("collision").get<std::vector<std::string>>();
			if (rows.size() != map.height ||
				std::ranges::any_of(rows, [&](const std::string &row) { return row.size() != map.width; }))
				throw std::runtime_error("collision data does not match the map size");

			for (std::size_t i = 0; i < map.solidTiles.size(); ++i)
				map.solidTiles[i] = rows[i / map.width][i % map.width] == '1';
		}

		return map;
	}

	template <typename Function>
	auto TryParse(std::string_view path, const Function &parse) -> std::optional<decltype(parse())>
	{
		try
		{
			return parse();
		}
		catch (const std::exception &error)
		{
			LETH_CORE_ERROR("[Tiles] Failed to load {}: {}", path, error.what());
			return std::nullopt;
		}
	}
} // namespace

namespace leth
{
	std::optional<TileSet> TileAssets::LoadTileSet(const VirtualFileSystem &vfs, std::string_view path)
	{
		if (!path.ends_with(TileSetExtension))
			return TiledLoader::LoadTileSet(vfs, path);

		const auto file = vfs.Read(path);
		return file ? ReadTileSet(path, file->GetText()) : std::nullopt;
	}

	std::optional<TileMap> TileAssets::LoadTileMap(const VirtualFileSystem &vfs, std::string_view path)
	{
		if (!path.ends_with(TileMapExtension))
			return TiledLoader::Load(vfs, path);

		const auto file = vfs.Read(path);
		return file ? ReadTileMap(path, file->GetText()) : std::nullopt;
	}

	std::optional<TileSet> TileAssets::ReadTileSet(std::string_view path, std::string_view text)
	{
		return TryParse(path, [&] { return ParseTileSet(path, text); });
	}

	std::optional<TileMap> TileAssets::ReadTileMap(std::string_view path, std::string_view text)
	{
		return TryParse(path, [&] { return ParseTileMap(path, text); });
	}

	std::string TileAssets::WriteTileSet(const TileSet &tileSet)
	{
		OrderedJson sources = OrderedJson::object();
		for (const TextureSlotInfo &slot : kTextureSlots)
		{
			if (const std::string &source = tileSet.sources.*slot.path; !source.empty())
				sources[slot.name] = source;
		}

		OrderedJson json = {{"sources", std::move(sources)},
							{"tileSize", {tileSet.tileWidth, tileSet.tileHeight}},
							{"margin", tileSet.margin},
							{"spacing", tileSet.spacing},
							{"columns", tileSet.columns},
							{"count", tileSet.tileCount}};

		for (const auto &[index, rects] : tileSet.colliders)
		{
			OrderedJson values = OrderedJson::array();
			for (const Rect2D &rect : rects)
				values.push_back(OrderedJson::array({ToJsonNumber(rect.position.x), ToJsonNumber(rect.position.y),
													 ToJsonNumber(rect.size.x), ToJsonNumber(rect.size.y)}));
			if (!values.empty())
				json["colliders"][std::to_string(index)] = std::move(values);
		}

		for (const SpriteClip &clip : tileSet.clips)
			json["clips"].push_back({{"name", clip.name},
									 {"first", clip.first},
									 {"count", clip.count},
									 {"fps", ToJsonNumber(clip.framesPerSecond)},
									 {"loop", clip.isLooping}});

		return ToJsonText(json);
	}

	std::string TileAssets::WriteTileMap(const TileMap &map)
	{
		OrderedJson json = {{"size", {map.width, map.height}},
							{"tileSize", {map.tileWidth, map.tileHeight}},
							{"tilesets", OrderedJson::array()},
							{"layers", OrderedJson::array()}};

		for (const auto &tileSet : map.tileSets)
			json["tilesets"].push_back(tileSet->path);

		for (const TileLayer &layer : map.layers)
		{
			OrderedJson rows = OrderedJson::array();
			for (std::uint32_t y = 0; y < map.height; ++y)
			{
				std::string row;
				for (std::uint32_t x = 0; x < map.width; ++x)
				{
					if (x > 0)
						row += ',';
					row += std::to_string(PackTile(layer.tiles[static_cast<std::size_t>(y) * map.width + x]));
				}
				rows.push_back(std::move(row));
			}

			json["layers"].push_back({{"name", layer.name},
									  {"tileset", layer.tileSet},
									  {"depth", layer.depth},
									  {"opacity", ToJsonNumber(layer.opacity)},
									  {"visible", layer.isVisible},
									  {"solid", layer.isSolid},
									  {"tiles", std::move(rows)}});
		}

		if (std::ranges::find(map.solidTiles, true) != map.solidTiles.end())
		{
			OrderedJson rows = OrderedJson::array();
			for (std::uint32_t y = 0; y < map.height; ++y)
			{
				std::string row(map.width, '0');
				for (std::uint32_t x = 0; x < map.width; ++x)
				{
					if (map.solidTiles[static_cast<std::size_t>(y) * map.width + x])
						row[x] = '1';
				}
				rows.push_back(std::move(row));
			}
			json["collision"] = std::move(rows);
		}

		return ToJsonText(json);
	}
} // namespace leth
