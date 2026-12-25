#include "Scene2d.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

#include "../../Assets/Texture.hpp"
#include "../../Assets/TextureLoader.hpp"
#include "../../Assets/TiledLoader.hpp"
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

	std::uint32_t GetOpacityColor(float opacity)
	{
		return (static_cast<std::uint32_t>(std::lround(std::clamp(opacity, 0.f, 1.f) * 255.f)) << 24) | 0x00FFFFFF;
	}
} // namespace

namespace leth
{
	Scene2D::Scene2D(const VirtualFileSystem &vfs, ARHIDriver &rhi, const InputEvents &input)
		: m_Vfs(vfs), m_Rhi(rhi), m_Physics(std::make_unique<Physics2D>(m_Registry)),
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

		for (const Trigger2D &event : m_Physics->GetTriggers())
		{
			if (const auto *trigger = m_Registry.try_get<const SceneTrigger2D>(event.trigger))
				ChangeScene(trigger->scene);
		}
	}

	void Scene2D::Draw(Renderer2D &renderer)
	{
		renderer.Begin(m_Camera);

		for (const auto [entity, transform, tileMap] : m_Registry.view<const Transform2D, const TileMap2D>().each())
			DrawTileMap(renderer, transform, tileMap);

		for (const auto [entity, transform, sprite] : m_Registry.view<const Transform2D, const Sprite2D>().each())
		{
			renderer.Draw(sprite.texture,
						  {.position = transform.position,
						   .size = sprite.size,
						   .uvMin = sprite.uvMin,
						   .uvMax = sprite.uvMax,
						   .rotation = transform.rotation,
						   .color = sprite.color},
						  sprite.layer);
		}

		renderer.End();
	}

	void Scene2D::DrawTileMap(Renderer2D &renderer, const Transform2D &transform, const TileMap2D &tileMap) const
	{
		const Vector2 renderSize = m_Rhi.GetRenderSize();
		if (m_Camera.zoom <= 0.f || renderSize.x <= 0.f || renderSize.y <= 0.f)
			return;

		const TileMap &map = *tileMap.map;
		const TileSet &tileSet = map.tileSet;
		const TileRange columns = GetVisibleTiles(transform.position.x, m_Camera.position.x,
												  renderSize.x * 0.5f / m_Camera.zoom, map.tileWidth, map.width);
		const TileRange rows = GetVisibleTiles(transform.position.y, m_Camera.position.y,
											   renderSize.y * 0.5f / m_Camera.zoom, map.tileHeight, map.height);

		const auto tileWidth = static_cast<float>(map.tileWidth);
		const auto tileHeight = static_cast<float>(map.tileHeight);

		for (const TileLayer &layer : map.layers)
		{
			const std::uint32_t color = GetOpacityColor(layer.opacity);

			for (std::uint32_t y = rows.begin; y < rows.end; ++y)
			{
				for (std::uint32_t x = columns.begin; x < columns.end; ++x)
				{
					const Tile &tile = layer.tiles[static_cast<std::size_t>(y) * layer.width + x];
					if (tile.id == 0)
						continue;

					const std::uint32_t index = tile.id - 1;
					const auto left = static_cast<float>(
						tileSet.margin + index % tileSet.columns * (tileSet.tileWidth + tileSet.spacing));
					const auto top = static_cast<float>(
						tileSet.margin + index / tileSet.columns * (tileSet.tileHeight + tileSet.spacing));

					SpriteInstance sprite{
						.position = {transform.position.x + (static_cast<float>(x) + 0.5f) * tileWidth,
									 transform.position.y + (static_cast<float>(y) + 0.5f) * tileHeight},
						.size = {tileWidth, tileHeight},
						.uvMin = {(left + kTexelInset) / tileMap.texture.size.x,
								  (top + kTexelInset) / tileMap.texture.size.y},
						.uvMax = {(left + tileWidth - kTexelInset) / tileMap.texture.size.x,
								  (top + tileHeight - kTexelInset) / tileMap.texture.size.y},
						.color = color};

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

					renderer.Draw(tileMap.texture.handle, sprite, tileMap.layer);
				}
			}
		}
	}

	entt::entity Scene2D::CreateEntity(std::string name, Vector2 position)
	{
		const entt::entity entity = m_Registry.create();
		m_Registry.emplace<Name>(entity, std::move(name));
		m_Registry.emplace<Transform2D>(entity, position);
		return entity;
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

	bool Scene2D::AddTileMap(entt::entity entity, std::string_view path, int layer)
	{
		auto map = TiledLoader::Load(m_Vfs, path);
		if (!map)
			return false;

		const auto texture = LoadTexture(map->tileSet.imagePath);
		if (!texture)
			return false;

		m_Registry.emplace<TileMap2D>(entity, std::make_shared<const TileMap>(std::move(*map)), *texture, layer);
		return true;
	}

	bool Scene2D::AddScript(entt::entity entity, std::string_view path)
	{
		const auto file = m_Vfs.Read(path);
		if (!file)
		{
			LETH_CORE_ERROR("[Scene] Failed to load the script: {}", path);
			return false;
		}

		return m_Scripts->Add(entity, path, file->GetText());
	}

	const std::string &Scene2D::GetScriptError() const
	{
		return m_Scripts->GetError();
	}

	void Scene2D::SetGravity(Vector2 gravity)
	{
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
