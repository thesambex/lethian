#pragma once

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <entt/entity/registry.hpp>

#include "../../CoreApi.hpp"
#include "Camera2D.hpp"
#include "Components2D.hpp"

namespace leth
{
	class ARHIDriver;
	class InputEvents;
	class Physics2D;
	class Renderer2D;
	class ScriptRuntime;
	class VirtualFileSystem;

	struct LETH_CORE_API Contact2D
	{
		entt::entity first = entt::null;
		entt::entity second = entt::null;
	};

	struct LETH_CORE_API Trigger2D
	{
		entt::entity trigger = entt::null;
		entt::entity visitor = entt::null;
	};

	class LETH_CORE_API Scene2D
	{
	public:
		Scene2D(const VirtualFileSystem &vfs, ARHIDriver &rhi, const InputEvents &input);
		~Scene2D();

		Scene2D(const Scene2D &) = delete;
		Scene2D &operator=(const Scene2D &) = delete;

		void Update(float deltaTime);
		void Draw(Renderer2D &renderer);
		void Draw(Renderer2D &renderer, const Camera2D &camera);

		entt::entity CreateEntity(std::string name, Vector2 position);
		void DestroyEntity(entt::entity entity);
		[[nodiscard]] entt::entity FindEntity(std::string_view name) const;
		void Clear();

		[[nodiscard]] std::optional<Texture2D> LoadTexture(std::string_view path);
		[[nodiscard]] std::shared_ptr<TileSet> LoadTileSet(std::string_view path);
		[[nodiscard]] std::shared_ptr<TileMap> LoadTileMap(std::string_view path);
		std::shared_ptr<TileSet> StoreTileSet(TileSet tileSet);
		std::shared_ptr<TileMap> StoreTileMap(TileMap map);

		void ForgetAsset(const std::string &path);

		[[nodiscard]] bool ResolveAssets(entt::entity entity);
		void RefreshTileSet(TileSet &tileSet);
		void FitCollider(entt::entity entity);

		[[nodiscard]] bool AddTileMap(entt::entity entity, std::string_view path, int layer = 0);
		[[nodiscard]] bool AddScript(entt::entity entity, std::string_view path);

		void SetGravity(Vector2 gravity);
		[[nodiscard]] Vector2 GetGravity() const
		{
			return m_Gravity;
		}

		void ChangeScene(std::string path);
		[[nodiscard]] std::optional<std::string> TakeNextScene();

		[[nodiscard]] const std::vector<Contact2D> &GetContacts() const;
		[[nodiscard]] const std::vector<Trigger2D> &GetTriggers() const;

		[[nodiscard]] const std::string &GetScriptError() const;

		[[nodiscard]] const std::vector<entt::entity> &GetEntities() const
		{
			return m_Entities;
		}

		[[nodiscard]] const std::map<std::string, std::shared_ptr<TileSet>> &GetTileSets() const
		{
			return m_TileSets;
		}

		[[nodiscard]] const std::map<std::string, std::shared_ptr<TileMap>> &GetTileMaps() const
		{
			return m_TileMaps;
		}

		[[nodiscard]] entt::registry &GetRegistry()
		{
			return m_Registry;
		}

		[[nodiscard]] Camera2D &GetCamera()
		{
			return m_Camera;
		}

	private:
		void DrawTileMap(Renderer2D &renderer, const Camera2D &camera, const Transform2D &transform,
						 const TileMap2D &tileMap) const;
		void DrawSprite(Renderer2D &renderer, const Transform2D &transform, const Sprite2D &sprite,
						const SpriteSheet2D *sheet) const;
		[[nodiscard]] bool ResolveTextures(const TextureSources &sources, TextureSet2D &textures);

	private:
		const VirtualFileSystem &m_Vfs;
		ARHIDriver &m_Rhi;
		const InputEvents &m_Input;

		entt::registry m_Registry;
		std::unique_ptr<Physics2D> m_Physics;
		std::vector<entt::entity> m_Entities;
		std::unordered_map<std::string, Texture2D> m_Textures;
		std::map<std::string, std::shared_ptr<TileSet>> m_TileSets;
		std::map<std::string, std::shared_ptr<TileMap>> m_TileMaps;
		Vector2 m_Gravity{0.f, 0.f};

		Camera2D m_Camera{};
		std::optional<std::string> m_NextScene;
		std::unique_ptr<ScriptRuntime> m_Scripts;
	};
} // namespace leth
