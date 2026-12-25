#pragma once

#include <entt/entity/registry.hpp>
#include <entt/meta/meta.hpp>

#include "../CoreApi.hpp"

namespace leth
{
	enum class PropertyHint
	{
		None,
		Angle,
		Color,
		Image,
		TileSet,
		TileMap,
		Script,
		Scene,
		Clip
	};

	struct PropertyInfo
	{
		PropertyHint hint = PropertyHint::None;
		float speed = 1.f;
		float min = 0.f;
		float max = 0.f;
		bool isResizable = false;
	};

	struct ComponentInfo
	{
		bool isRemovable = true;
		bool (*has)(const entt::registry &registry, entt::entity entity) = nullptr;
		void *(*get)(entt::registry &registry, entt::entity entity) = nullptr;
		void (*add)(entt::registry &registry, entt::entity entity) = nullptr;
		void (*remove)(entt::registry &registry, entt::entity entity) = nullptr;
	};

	template <typename Component> [[nodiscard]] ComponentInfo MakeComponentInfo(bool isRemovable = true)
	{
		return {.isRemovable = isRemovable,
				.has = [](const entt::registry &registry, entt::entity entity) {
					return registry.all_of<Component>(entity);
				},
				.get = [](entt::registry &registry, entt::entity entity) -> void * {
					return registry.try_get<Component>(entity);
				},
				.add = [](entt::registry &registry, entt::entity entity) {
					(void)registry.get_or_emplace<Component>(entity);
				},
				.remove = [](entt::registry &registry, entt::entity entity) { registry.remove<Component>(entity); }};
	}

	class LETH_CORE_API Reflection
	{
	public:
		[[nodiscard]] static entt::meta_ctx &GetContext();
	};
} // namespace leth
