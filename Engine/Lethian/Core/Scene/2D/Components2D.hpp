#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include "../../CoreApi.hpp"
#include "../../Math/Vector2.hpp"
#include "../../RHI/Sprite.hpp"
#include "Tiles.hpp"

namespace leth
{
	enum class BodyType2D
	{
		Static,
		Kinematic,
		Dynamic
	};

	struct LETH_CORE_API Texture2D
	{
		TextureHandle handle = TextureHandle::Invalid;
		Vector2 size{0.f, 0.f};
	};

	struct LETH_CORE_API Name
	{
		std::string value;
	};

	struct LETH_CORE_API Transform2D
	{
		Vector2 position{0.f, 0.f};
		float rotation = 0.f;
	};

	struct LETH_CORE_API Sprite2D
	{
		TextureHandle texture = TextureHandle::Invalid;
		Vector2 size{0.f, 0.f};
		Vector2 uvMin{0.f, 0.f};
		Vector2 uvMax{1.f, 1.f};
		std::uint32_t color = 0xFFFFFFFF;
		int layer = 0;
	};

	struct LETH_CORE_API TileMap2D
	{
		std::shared_ptr<const TileMap> map;
		Texture2D texture;
		int layer = 0;
	};

	struct LETH_CORE_API RigidBody2D
	{
		BodyType2D type = BodyType2D::Dynamic;
		Vector2 velocity{0.f, 0.f};
		float gravityScale = 1.f;
		bool isRotationFixed = true;
	};

	struct LETH_CORE_API BoxCollider2D
	{
		Vector2 size{0.f, 0.f};
		Vector2 offset{0.f, 0.f};
		float friction = 0.f;
		float restitution = 0.f;
		bool isTrigger = false;
	};

	struct LETH_CORE_API SceneTrigger2D
	{
		std::string scene;
	};
} // namespace leth
