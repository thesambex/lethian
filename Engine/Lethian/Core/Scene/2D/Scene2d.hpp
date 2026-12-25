#pragma once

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

		entt::entity CreateEntity(std::string name, Vector2 position);
		[[nodiscard]] entt::entity FindEntity(std::string_view name) const;

		[[nodiscard]] std::optional<Texture2D> LoadTexture(std::string_view path);
		[[nodiscard]] bool AddTileMap(entt::entity entity, std::string_view path, int layer = 0);
		[[nodiscard]] bool AddScript(entt::entity entity, std::string_view path);

		void SetGravity(Vector2 gravity);
		void ChangeScene(std::string path);
		[[nodiscard]] std::optional<std::string> TakeNextScene();

		[[nodiscard]] const std::vector<Contact2D> &GetContacts() const;
		[[nodiscard]] const std::vector<Trigger2D> &GetTriggers() const;

		[[nodiscard]] const std::string &GetScriptError() const;

		[[nodiscard]] entt::registry &GetRegistry()
		{
			return m_Registry;
		}

		[[nodiscard]] Camera2D &GetCamera()
		{
			return m_Camera;
		}

	private:
		void DrawTileMap(Renderer2D &renderer, const Transform2D &transform, const TileMap2D &tileMap) const;

	private:
		const VirtualFileSystem &m_Vfs;
		ARHIDriver &m_Rhi;

		entt::registry m_Registry;
		std::unique_ptr<Physics2D> m_Physics;
		std::unordered_map<std::string, Texture2D> m_Textures;

		Camera2D m_Camera{};
		std::optional<std::string> m_NextScene;
		std::unique_ptr<ScriptRuntime> m_Scripts;
	};
} // namespace leth
