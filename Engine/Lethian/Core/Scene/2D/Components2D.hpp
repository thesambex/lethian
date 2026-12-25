#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

#include "../../Assets/TextureSources.hpp"
#include "../../CoreApi.hpp"
#include "../../Math/Rect2D.hpp"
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

	struct LETH_CORE_API TextureSet2D
	{
		std::array<Texture2D, kTextureSlots.size()> textures{};

		[[nodiscard]] const Texture2D &Get(TextureSlot slot) const
		{
			return textures[static_cast<std::size_t>(slot)];
		}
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
		TextureSources sources;
		Rect2D region;
		Vector2 size{0.f, 0.f};
		std::uint32_t color = 0xFFFFFFFF;
		int layer = 0;

		TextureSet2D textures;
	};

	struct LETH_CORE_API SpriteSheet2D
	{
		std::string path;
		std::string clip;
		std::uint32_t frame = 0;

		std::shared_ptr<TileSet> sheet;
		float time = 0.f;

		[[nodiscard]] std::uint32_t GetFrame() const;
		void Play(std::string name);
	};

	struct LETH_CORE_API TileMap2D
	{
		std::string path;
		int layer = 0;

		std::shared_ptr<TileMap> map;
		std::vector<TextureSet2D> textures;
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

	struct LETH_CORE_API Script2D
	{
		std::string path;
	};
} // namespace leth
