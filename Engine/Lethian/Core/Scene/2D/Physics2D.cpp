#include "Physics2D.hpp"

#include <cstdint>

namespace
{
	constexpr float kPixelsPerMeter = 16.f;
	constexpr float kStep = 1.f / 60.f;
	constexpr int kSubSteps = 4;

	struct PhysicsBody
	{
		b2BodyId id = b2_nullBodyId;
		Vector2 position{0.f, 0.f};
		float rotation = 0.f;
	};

	void *ToUserData(entt::entity entity)
	{
		return reinterpret_cast<void *>(static_cast<std::uintptr_t>(entt::to_integral(entity)) + 1);
	}

	entt::entity GetEntity(b2ShapeId shape)
	{
		if (!b2Shape_IsValid(shape))
			return entt::null;

		const auto value = reinterpret_cast<std::uintptr_t>(b2Shape_GetUserData(shape));
		return value == 0 ? entt::entity{entt::null} : static_cast<entt::entity>(value - 1);
	}

	b2BodyType GetBodyType(leth::BodyType2D type)
	{
		switch (type)
		{
		case leth::BodyType2D::Dynamic:
			return b2_dynamicBody;
		case leth::BodyType2D::Kinematic:
			return b2_kinematicBody;
		default:
			return b2_staticBody;
		}
	}
} // namespace

namespace leth
{
	Physics2D::Physics2D(entt::registry &registry) : m_Registry(registry)
	{
		b2SetLengthUnitsPerMeter(kPixelsPerMeter);

		b2WorldDef worldDef = b2DefaultWorldDef();
		worldDef.gravity = {0.f, 0.f};
		m_World = b2CreateWorld(&worldDef);

		m_Registry.on_destroy<PhysicsBody>().connect<&Physics2D::OnBodyDestroyed>(*this);
	}

	Physics2D::~Physics2D()
	{
		m_Registry.on_destroy<PhysicsBody>().disconnect<&Physics2D::OnBodyDestroyed>(*this);
		b2DestroyWorld(m_World);
	}

	void Physics2D::SetGravity(Vector2 gravity)
	{
		b2World_SetGravity(m_World, {gravity.x, gravity.y});
	}

	void Physics2D::Update(float deltaTime)
	{
		m_Contacts.clear();
		m_Triggers.clear();

		CreateBodies();
		WriteBodies();

		for (m_Accumulator += deltaTime; m_Accumulator >= kStep; m_Accumulator -= kStep)
		{
			b2World_Step(m_World, kStep, kSubSteps);
			ReadEvents();
		}

		ReadBodies();
	}

	void Physics2D::CreateBodies()
	{
		for (const auto [entity, transform, collider] :
			 m_Registry.view<const Transform2D, const BoxCollider2D>(entt::exclude<PhysicsBody>).each())
			CreateBoxBody(entity, transform, collider);

		for (const auto [entity, transform, tileMap] :
			 m_Registry.view<const Transform2D, const TileMap2D>(entt::exclude<PhysicsBody>).each())
			CreateTileBody(entity, transform, *tileMap.map);
	}

	void Physics2D::CreateBoxBody(entt::entity entity, const Transform2D &transform, const BoxCollider2D &collider)
	{
		b2BodyDef bodyDef = b2DefaultBodyDef();
		bodyDef.type = b2_staticBody;
		bodyDef.position = {transform.position.x, transform.position.y};
		bodyDef.rotation = b2MakeRot(transform.rotation);

		if (const auto *body = m_Registry.try_get<const RigidBody2D>(entity))
		{
			bodyDef.type = GetBodyType(body->type);
			bodyDef.linearVelocity = {body->velocity.x, body->velocity.y};
			bodyDef.gravityScale = body->gravityScale;
			bodyDef.motionLocks.angularZ = body->isRotationFixed;
		}

		b2ShapeDef shapeDef = b2DefaultShapeDef();
		shapeDef.userData = ToUserData(entity);
		shapeDef.material.friction = collider.friction;
		shapeDef.material.restitution = collider.restitution;
		shapeDef.isSensor = collider.isTrigger;
		shapeDef.enableSensorEvents = true;
		shapeDef.enableContactEvents = true;

		const b2BodyId id = b2CreateBody(m_World, &bodyDef);
		const b2Polygon box = b2MakeOffsetBox(collider.size.x * 0.5f, collider.size.y * 0.5f,
											  {collider.offset.x, collider.offset.y}, b2Rot_identity);
		b2CreatePolygonShape(id, &shapeDef, &box);

		m_Registry.emplace<PhysicsBody>(entity, id, transform.position, transform.rotation);
	}

	void Physics2D::CreateTileBody(entt::entity entity, const Transform2D &transform, const TileMap &map)
	{
		b2BodyDef bodyDef = b2DefaultBodyDef();
		bodyDef.position = {transform.position.x, transform.position.y};

		b2ShapeDef shapeDef = b2DefaultShapeDef();
		shapeDef.userData = ToUserData(entity);
		shapeDef.material.friction = 0.f;
		shapeDef.enableContactEvents = true;

		const b2BodyId id = b2CreateBody(m_World, &bodyDef);
		const auto tileWidth = static_cast<float>(map.tileWidth);
		const auto tileHeight = static_cast<float>(map.tileHeight);

		std::vector<bool> pending = map.solidTiles;
		const auto isPending = [&](std::uint32_t x, std::uint32_t y) {
			return pending[static_cast<std::size_t>(y) * map.width + x];
		};

		for (std::uint32_t y = 0; y < map.height && !pending.empty(); ++y)
		{
			for (std::uint32_t x = 0; x < map.width; ++x)
			{
				if (!isPending(x, y))
					continue;

				std::uint32_t endX = x + 1;
				while (endX < map.width && isPending(endX, y))
					++endX;

				const auto isRowPending = [&](std::uint32_t row) {
					for (std::uint32_t column = x; column < endX; ++column)
					{
						if (!isPending(column, row))
							return false;
					}
					return true;
				};

				std::uint32_t endY = y + 1;
				while (endY < map.height && isRowPending(endY))
					++endY;

				for (std::uint32_t row = y; row < endY; ++row)
				{
					for (std::uint32_t column = x; column < endX; ++column)
						pending[static_cast<std::size_t>(row) * map.width + column] = false;
				}

				const b2Vec2 half{static_cast<float>(endX - x) * tileWidth * 0.5f,
								  static_cast<float>(endY - y) * tileHeight * 0.5f};
				const b2Vec2 center{static_cast<float>(x) * tileWidth + half.x,
									static_cast<float>(y) * tileHeight + half.y};
				const b2Polygon box = b2MakeOffsetBox(half.x, half.y, center, b2Rot_identity);
				b2CreatePolygonShape(id, &shapeDef, &box);
			}
		}

		m_Registry.emplace<PhysicsBody>(entity, id, transform.position, 0.f);
	}

	void Physics2D::OnBodyDestroyed(entt::registry &registry, entt::entity entity)
	{
		b2DestroyBody(registry.get<PhysicsBody>(entity).id);
	}

	void Physics2D::WriteBodies()
	{
		for (const auto [entity, transform, body] : m_Registry.view<const Transform2D, PhysicsBody>().each())
		{
			if (transform.position.x != body.position.x || transform.position.y != body.position.y ||
				transform.rotation != body.rotation)
			{
				b2Body_SetTransform(body.id, {transform.position.x, transform.position.y},
									b2MakeRot(transform.rotation));
				body.position = transform.position;
				body.rotation = transform.rotation;
			}
		}

		for (const auto [entity, rigidBody, body] : m_Registry.view<const RigidBody2D, const PhysicsBody>().each())
			b2Body_SetLinearVelocity(body.id, {rigidBody.velocity.x, rigidBody.velocity.y});
	}

	void Physics2D::ReadBodies()
	{
		for (const auto [entity, transform, rigidBody, body] :
			 m_Registry.view<Transform2D, RigidBody2D, PhysicsBody>().each())
		{
			const auto position = b2Body_GetPosition(body.id);
			const b2Vec2 velocity = b2Body_GetLinearVelocity(body.id);

			transform.position = {static_cast<float>(position.x), static_cast<float>(position.y)};
			if (!rigidBody.isRotationFixed)
				transform.rotation = b2Rot_GetAngle(b2Body_GetRotation(body.id));
			rigidBody.velocity = {velocity.x, velocity.y};

			body.position = transform.position;
			body.rotation = transform.rotation;
		}
	}

	void Physics2D::ReadEvents()
	{
		const b2ContactEvents contacts = b2World_GetContactEvents(m_World);
		for (int i = 0; i < contacts.beginCount; ++i)
		{
			const entt::entity first = GetEntity(contacts.beginEvents[i].shapeIdA);
			const entt::entity second = GetEntity(contacts.beginEvents[i].shapeIdB);
			if (m_Registry.valid(first) && m_Registry.valid(second))
				m_Contacts.push_back({.first = first, .second = second});
		}

		const b2SensorEvents sensors = b2World_GetSensorEvents(m_World);
		for (int i = 0; i < sensors.beginCount; ++i)
		{
			const entt::entity trigger = GetEntity(sensors.beginEvents[i].sensorShapeId);
			const entt::entity visitor = GetEntity(sensors.beginEvents[i].visitorShapeId);
			if (m_Registry.valid(trigger) && m_Registry.valid(visitor))
				m_Triggers.push_back({.trigger = trigger, .visitor = visitor});
		}
	}
} // namespace leth
