#pragma once

#include <vector>

#include <box2d/box2d.h>
#include <entt/entity/registry.hpp>

#include "Components2D.hpp"
#include "Scene2d.hpp"

namespace leth
{
	class Physics2D
	{
	public:
		explicit Physics2D(entt::registry &registry);
		~Physics2D();

		Physics2D(const Physics2D &) = delete;
		Physics2D &operator=(const Physics2D &) = delete;

		void SetGravity(Vector2 gravity);
		void Update(float deltaTime);

		[[nodiscard]] const std::vector<Contact2D> &GetContacts() const
		{
			return m_Contacts;
		}

		[[nodiscard]] const std::vector<Trigger2D> &GetTriggers() const
		{
			return m_Triggers;
		}

	private:
		void CreateBodies();
		void CreateBoxBody(entt::entity entity, const Transform2D &transform, const BoxCollider2D &collider);
		void CreateTileBody(entt::entity entity, const Transform2D &transform, const TileMap &map);
		void OnBodyDestroyed(entt::registry &registry, entt::entity entity);

		void WriteBodies();
		void ReadBodies();
		void ReadEvents();

	private:
		entt::registry &m_Registry;
		b2WorldId m_World = b2_nullWorldId;
		float m_Accumulator = 0.f;

		std::vector<Contact2D> m_Contacts;
		std::vector<Trigger2D> m_Triggers;
	};
} // namespace leth
