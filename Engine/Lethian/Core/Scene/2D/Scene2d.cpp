#include "Scene2d.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

#include "../../Assets/Texture.hpp"
#include "../../Assets/TextureLoader.hpp"
#include "../../Assets/TileAssets.hpp"
#include "../../Filesystem/VirtualFileSystem.hpp"
#include "../../RHI/RHIDriver.hpp"
#include "../../Script/ScriptRuntime.hpp"
#include "../../Utils/Logger.hpp"
#include "Physics2D.hpp"
#include "Renderer2D.hpp"

namespace
{
	constexpr float kTexelInset = 0.01f;

	struct TileRange
	{
		std::uint32_t begin;
		std::uint32_t end;
	};

	TileRange GetVisibleTiles(float origin, float center, float halfView, std::uint32_t tileSize, std::uint32_t count)
	{
		const auto size = static_cast<float>(tileSize);
		const auto limit = static_cast<float>(count);
		const float begin = std::clamp(std::floor((center - halfView - origin) / size), 0.f, limit);
		const float end = std::clamp(std::ceil((center + halfView - origin) / size), 0.f, limit);
		return {static_cast<std::uint32_t>(begin), static_cast<std::uint32_t>(end)};
	}

	void SetRegion(leth::SpriteInstance &sprite, const Rect2D &region, Vector2 textureSize, float inset)
	{
		sprite.uvMin = {(region.position.x + inset) / textureSize.x, (region.position.y + inset) / textureSize.y};
		sprite.uvMax = {(region.position.x + region.size.x - inset) / textureSize.x,
						(region.position.y + region.size.y - inset) / textureSize.y};
	}

	std::uint32_t GetOpacityColor(float opacity)
	{
		return (static_cast<std::uint32_t>(std::lround(std::clamp(opacity, 0.f, 1.f) * 255.f)) << 24) | 0x00FFFFFF;
	}
} // namespace

namespace leth
{
	Scene2D::Scene2D(const VirtualFileSystem &vfs, ARHIDriver &rhi, const InputEvents &input)
		: m_Vfs(vfs), m_Rhi(rhi), m_Input(input), m_Physics(std::make_unique<Physics2D>(m_Registry)),
		  m_Scripts(std::make_unique<ScriptRuntime>(m_Registry, m_Camera, input))
	{
	}

	Scene2D::~Scene2D()
	{
		for (const auto &[path, texture] : m_Textures)
			m_Rhi.DestroyTexture(texture.handle);
	}

	void Scene2D::Update(float deltaTime)
	{
		m_Scripts->Update(deltaTime);
		m_Physics->Update(deltaTime);

		for (const auto [entity, sheet] : m_Registry.view<SpriteSheet2D>().each())
			sheet.time += deltaTime;

		for (const Trigger2D &event : m_Physics->GetTriggers())
		{
			if (const auto *trigger = m_Registry.try_get<const SceneTrigger2D>(event.trigger))
				ChangeScene(trigger->scene);
		}
	}

	void Scene2D::Draw(Renderer2D &renderer)
	{
		Draw(renderer, m_Camera);
	}

	void Scene2D::Draw(Renderer2D &renderer, const Camera2D &camera)
	{
		renderer.Begin(camera);

		for (const auto [entity, transform, tileMap] : m_Registry.view<const Transform2D, const TileMap2D>().each())
			DrawTileMap(renderer, camera, transform, tileMap);

		for (const auto [entity, transform, sprite] : m_Registry.view<const Transform2D, const Sprite2D>().each())
			DrawSprite(renderer, transform, sprite, m_Registry.try_get<const SpriteSheet2D>(entity));

		renderer.End();
	}

	void Scene2D::DrawSprite(Renderer2D &renderer, const Transform2D &transform, const Sprite2D &sprite,
							 const SpriteSheet2D *sheet) const
	{
		const Texture2D &texture = sprite.textures.Get(TextureSlot::Albedo);
		SpriteInstance instance{.position = transform.position,
								.size = sprite.size,
								.rotation = transform.rotation,
								.color = sprite.color};

		if (sheet && sheet->sheet)
		{
			const Rect2D frame = sheet->sheet->GetTileRect(sheet->GetFrame());
			if (frame.IsEmpty())
				return;
			SetRegion(instance, frame, texture.size, kTexelInset);
		}
		else if (!sprite.region.IsEmpty())
		{
			SetRegion(instance, sprite.region, texture.size, 0.f);
		}

		renderer.Draw(texture.handle, instance, sprite.layer);
	}

	void Scene2D::DrawTileMap(Renderer2D &renderer, const Camera2D &camera, const Transform2D &transform,
							  const TileMap2D &tileMap) const
	{
		const Vector2 renderSize = m_Rhi.GetRenderSize();
		if (!tileMap.map || camera.zoom <= 0.f || renderSize.x <= 0.f || renderSize.y <= 0.f)
			return;

		const TileMap &map = *tileMap.map;
		const TileRange columns = GetVisibleTiles(transform.position.x, camera.position.x,
												  renderSize.x * 0.5f / camera.zoom, map.tileWidth, map.width);
		const TileRange rows = GetVisibleTiles(transform.position.y, camera.position.y,
											   renderSize.y * 0.5f / camera.zoom, map.tileHeight, map.height);

		const auto tileWidth = static_cast<float>(map.tileWidth);
		const auto tileHeight = static_cast<float>(map.tileHeight);
		int order = -static_cast<int>(map.layers.size());

		for (const TileLayer &layer : map.layers)
		{
			const int layerOrder = order++;
			const TileSet *tileSet = map.GetTileSet(layer);
			if (!layer.isVisible || !tileSet || layer.tileSet >= tileMap.textures.size())
				continue;

			const Texture2D &texture = tileMap.textures[layer.tileSet].Get(TextureSlot::Albedo);
			const std::uint32_t color = GetOpacityColor(layer.opacity);

			for (std::uint32_t y = rows.begin; y < rows.end; ++y)
			{
				for (std::uint32_t x = columns.begin; x < columns.end; ++x)
				{
					const Tile &tile = layer.tiles[static_cast<std::size_t>(y) * layer.width + x];
					if (tile.id == 0 || tile.id > tileSet->tileCount)
						continue;

					SpriteInstance sprite{
						.position = {transform.position.x + (static_cast<float>(x) + 0.5f) * tileWidth,
									 transform.position.y + (static_cast<float>(y) + 0.5f) * tileHeight},
						.size = {tileWidth, tileHeight},
						.color = color};
					SetRegion(sprite, tileSet->GetTileRect(tile.id - 1), texture.size, kTexelInset);

					bool isFlippedX = tile.isFlippedHorizontally;
					bool isFlippedY = tile.isFlippedVertically;
					if (tile.isFlippedDiagonally)
					{
						isFlippedX = tile.isFlippedVertically;
						isFlippedY = !tile.isFlippedHorizontally;
						sprite.size = {tileHeight, tileWidth};
						sprite.rotation = std::numbers::pi_v<float> * 0.5f;
					}

					if (isFlippedX)
						std::swap(sprite.uvMin.x, sprite.uvMax.x);
					if (isFlippedY)
						std::swap(sprite.uvMin.y, sprite.uvMax.y);

					renderer.Draw(texture.handle, sprite, tileMap.layer + layer.depth, layerOrder);
				}
			}
		}
	}

	entt::entity Scene2D::CreateEntity(std::string name, Vector2 position)
	{
		const entt::entity entity = m_Registry.create();
		m_Registry.emplace<Name>(entity, std::move(name));
		m_Registry.emplace<Transform2D>(entity, position);
		m_Entities.push_back(entity);
		return entity;
	}

	void Scene2D::DestroyEntity(entt::entity entity)
	{
		std::erase(m_Entities, entity);
		if (m_Registry.valid(entity))
			m_Registry.destroy(entity);
	}

	void Scene2D::Clear()
	{
		m_Entities.clear();
		m_Registry.clear();
		m_Scripts = std::make_unique<ScriptRuntime>(m_Registry, m_Camera, m_Input);
		m_Camera = {};
		SetGravity({0.f, 0.f});
	}

	entt::entity Scene2D::FindEntity(std::string_view name) const
	{
		for (const auto [entity, component] : m_Registry.view<const Name>().each())
		{
			if (component.value == name)
				return entity;
		}
		return entt::null;
	}

	std::optional<Texture2D> Scene2D::LoadTexture(std::string_view path)
	{
		const auto key = VirtualFileSystem::Normalize(path);
		if (!key)
			return std::nullopt;

		if (const auto loaded = m_Textures.find(*key); loaded != m_Textures.end())
			return loaded->second;

		const auto data = TextureLoader::Load(m_Vfs, *key);
		if (!data)
		{
			LETH_CORE_ERROR("[Scene] Failed to load the image: {}", path);
			return std::nullopt;
		}

		const Texture2D texture{.handle = m_Rhi.CreateTexture(*data),
								.size = {static_cast<float>(data->width), static_cast<float>(data->height)}};
		if (texture.handle == TextureHandle::Invalid)
			return std::nullopt;

		m_Textures.emplace(*key, texture);
		return texture;
	}

	bool Scene2D::ResolveTextures(const TextureSources &sources, TextureSet2D &textures)
	{
		TextureSet2D resolved;
		for (const TextureSlotInfo &slot : kTextureSlots)
		{
			const std::string &path = sources.*slot.path;
			if (path.empty())
				continue;

			const auto texture = LoadTexture(path);
			if (!texture)
				return false;
			resolved.textures[static_cast<std::size_t>(slot.slot)] = *texture;
		}

		textures = resolved;
		return true;
	}

	std::shared_ptr<TileSet> Scene2D::LoadTileSet(std::string_view path)
	{
		const auto key = VirtualFileSystem::Normalize(path);
		if (!key)
			return nullptr;

		if (const auto loaded = m_TileSets.find(*key); loaded != m_TileSets.end())
			return loaded->second;

		auto tileSet = TileAssets::LoadTileSet(m_Vfs, *key);
		return tileSet ? StoreTileSet(std::move(*tileSet)) : nullptr;
	}

	std::shared_ptr<TileMap> Scene2D::LoadTileMap(std::string_view path)
	{
		const auto key = VirtualFileSystem::Normalize(path);
		if (!key)
			return nullptr;

		if (const auto loaded = m_TileMaps.find(*key); loaded != m_TileMaps.end())
			return loaded->second;

		auto map = TileAssets::LoadTileMap(m_Vfs, *key);
		return map ? StoreTileMap(std::move(*map)) : nullptr;
	}

	std::shared_ptr<TileSet> Scene2D::StoreTileSet(TileSet tileSet)
	{
		auto &stored = m_TileSets[tileSet.path];
		if (stored)
			*stored = std::move(tileSet);
		else
			stored = std::make_shared<TileSet>(std::move(tileSet));
		return stored;
	}

	std::shared_ptr<TileMap> Scene2D::StoreTileMap(TileMap map)
	{
		for (std::shared_ptr<TileSet> &tileSet : map.tileSets)
		{
			tileSet = LoadTileSet(tileSet->path);
			if (!tileSet)
				return nullptr;
		}

		auto &stored = m_TileMaps[map.path];
		if (stored)
			*stored = std::move(map);
		else
			stored = std::make_shared<TileMap>(std::move(map));
		return stored;
	}

	void Scene2D::ForgetAsset(const std::string &path)
	{
		m_TileSets.erase(path);
		m_TileMaps.erase(path);
	}

	bool Scene2D::ResolveAssets(entt::entity entity)
	{
		if (auto *tileMap = m_Registry.try_get<TileMap2D>(entity))
		{
			std::shared_ptr<TileMap> map;
			std::vector<TextureSet2D> textures;
			if (!tileMap->path.empty())
			{
				map = LoadTileMap(tileMap->path);
				if (!map)
					return false;

				textures.resize(map->tileSets.size());
				for (std::size_t i = 0; i < textures.size(); ++i)
				{
					if (!ResolveTextures(map->tileSets[i]->sources, textures[i]))
						return false;
				}
			}

			tileMap->map = std::move(map);
			tileMap->textures = std::move(textures);
		}

		auto *sheet = m_Registry.try_get<SpriteSheet2D>(entity);
		if (sheet)
		{
			auto tileSet = sheet->path.empty() ? nullptr : LoadTileSet(sheet->path);
			if (!sheet->path.empty() && !tileSet)
				return false;

			sheet->sheet = std::move(tileSet);
			(void)m_Registry.get_or_emplace<Sprite2D>(entity);
		}

		if (auto *sprite = m_Registry.try_get<Sprite2D>(entity))
		{
			const TileSet *tileSet = sheet ? sheet->sheet.get() : nullptr;
			if (!ResolveTextures(tileSet ? tileSet->sources : sprite->sources, sprite->textures))
				return false;

			if (sprite->size.x <= 0.f || sprite->size.y <= 0.f)
			{
				if (tileSet)
					sprite->size = {static_cast<float>(tileSet->tileWidth), static_cast<float>(tileSet->tileHeight)};
				else
					sprite->size =
						sprite->region.IsEmpty() ? sprite->textures.Get(TextureSlot::Albedo).size : sprite->region.size;
			}
		}

		return true;
	}

	void Scene2D::RefreshTileSet(TileSet &tileSet)
	{
		if (!tileSet.sources.albedo.empty())
		{
			if (const auto texture = LoadTexture(tileSet.sources.albedo))
				tileSet.FitGrid(texture->size);
		}

		for (const entt::entity entity : std::vector(m_Entities))
		{
			const auto *tileMap = m_Registry.try_get<const TileMap2D>(entity);
			const auto *sheet = m_Registry.try_get<const SpriteSheet2D>(entity);
			const bool isUsed = (sheet && sheet->sheet.get() == &tileSet) ||
								(tileMap && tileMap->map &&
								 std::ranges::any_of(tileMap->map->tileSets,
													 [&](const auto &entry) { return entry.get() == &tileSet; }));
			if (isUsed && !ResolveAssets(entity))
				LETH_CORE_ERROR("[Scene] Failed to refresh the tileset: {}", tileSet.path);
		}
	}

	void Scene2D::FitCollider(entt::entity entity)
	{
		auto &collider = m_Registry.get_or_emplace<BoxCollider2D>(entity);
		collider.offset = {0.f, 0.f};

		const auto *sprite = m_Registry.try_get<const Sprite2D>(entity);
		if (!sprite)
			return;

		collider.size = sprite->size;

		const auto *sheet = m_Registry.try_get<const SpriteSheet2D>(entity);
		if (!sheet || !sheet->sheet || sheet->sheet->tileWidth == 0 || sheet->sheet->tileHeight == 0)
			return;

		const auto shapes = sheet->sheet->colliders.find(sheet->GetFrame());
		if (shapes == sheet->sheet->colliders.end() || shapes->second.empty())
			return;

		const Rect2D &shape = shapes->second.front();
		const Vector2 scale{sprite->size.x / static_cast<float>(sheet->sheet->tileWidth),
							sprite->size.y / static_cast<float>(sheet->sheet->tileHeight)};
		collider.size = {shape.size.x * scale.x, shape.size.y * scale.y};
		collider.offset = {(shape.position.x + shape.size.x * 0.5f) * scale.x - sprite->size.x * 0.5f,
						   (shape.position.y + shape.size.y * 0.5f) * scale.y - sprite->size.y * 0.5f};
	}

	bool Scene2D::AddTileMap(entt::entity entity, std::string_view path, int layer)
	{
		m_Registry.emplace_or_replace<TileMap2D>(entity, std::string(path), layer);
		return ResolveAssets(entity);
	}

	bool Scene2D::AddScript(entt::entity entity, std::string_view path)
	{
		const auto file = m_Vfs.Read(path);
		if (!file)
		{
			LETH_CORE_ERROR("[Scene] Failed to load the script: {}", path);
			return false;
		}

		m_Registry.emplace_or_replace<Script2D>(entity, std::string(path));
		return m_Scripts->Add(entity, path, file->GetText());
	}

	const std::string &Scene2D::GetScriptError() const
	{
		return m_Scripts->GetError();
	}

	void Scene2D::SetGravity(Vector2 gravity)
	{
		m_Gravity = gravity;
		m_Physics->SetGravity(gravity);
	}

	void Scene2D::ChangeScene(std::string path)
	{
		m_NextScene = std::move(path);
	}

	std::optional<std::string> Scene2D::TakeNextScene()
	{
		return std::exchange(m_NextScene, std::nullopt);
	}

	const std::vector<Contact2D> &Scene2D::GetContacts() const
	{
		return m_Physics->GetContacts();
	}

	const std::vector<Trigger2D> &Scene2D::GetTriggers() const
	{
		return m_Physics->GetTriggers();
	}
} // namespace leth
