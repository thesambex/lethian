#include "SceneLoader.hpp"

#include <algorithm>
#include <array>
#include <initializer_list>
#include <numbers>
#include <stdexcept>
#include <utility>

#include <nlohmann/json.hpp>

#include "../Filesystem/VirtualFileSystem.hpp"
#include "../Scene/2D/Scene2d.hpp"
#include "../Utils/Logger.hpp"

namespace
{
	using Json = nlohmann::json;

	constexpr std::array<std::pair<std::string_view, leth::BodyType2D>, 3> kBodyTypes = {
		{{"static", leth::BodyType2D::Static},
		 {"kinematic", leth::BodyType2D::Kinematic},
		 {"dynamic", leth::BodyType2D::Dynamic}}};

	void CheckKeys(const Json &json, std::initializer_list<std::string_view> allowed)
	{
		for (const auto &[key, value] : json.get_ref<const Json::object_t &>())
		{
			if (std::ranges::find(allowed, key) == allowed.end())
				throw std::runtime_error("unknown field \"" + key + "\"");
		}
	}

	Vector2 ReadVector(const Json &json)
	{
		const auto values = json.get<std::array<float, 2>>();
		if (json.size() != values.size())
			throw std::runtime_error("expected [x, y]");
		return {values[0], values[1]};
	}

	Vector2 ReadVector(const Json &json, const char *key, Vector2 fallback)
	{
		return json.contains(key) ? ReadVector(json.at(key)) : fallback;
	}

	Vector2 ReadSize(const Json &json, const char *key, Vector2 fallback)
	{
		const Vector2 size = ReadVector(json, key, fallback);
		if (size.x <= 0.f || size.y <= 0.f)
			throw std::runtime_error(std::string("\"") + key + "\" must be greater than zero");
		return size;
	}

	leth::Sprite2D ReadSprite(leth::Scene2D &scene, const Json &json)
	{
		CheckKeys(json, {"image", "source", "size", "layer"});

		const auto image = json.at("image").get<std::string>();
		const auto texture = scene.LoadTexture(image);
		if (!texture)
			throw std::runtime_error("failed to load the image " + image);

		leth::Sprite2D sprite{.texture = texture->handle, .size = texture->size, .layer = json.value("layer", 0)};

		if (json.contains("source"))
		{
			const auto source = json.at("source").get<std::array<float, 4>>();
			if (source[0] < 0.f || source[1] < 0.f || source[2] <= 0.f || source[3] <= 0.f ||
				source[0] + source[2] > texture->size.x || source[1] + source[3] > texture->size.y)
				throw std::runtime_error("\"source\" is outside of " + image);

			sprite.size = {source[2], source[3]};
			sprite.uvMin = {source[0] / texture->size.x, source[1] / texture->size.y};
			sprite.uvMax = {(source[0] + source[2]) / texture->size.x, (source[1] + source[3]) / texture->size.y};
		}

		sprite.size = ReadSize(json, "size", sprite.size);
		return sprite;
	}

	leth::RigidBody2D ReadBody(const Json &json)
	{
		CheckKeys(json, {"type", "velocity", "gravityScale", "fixedRotation"});

		const auto name = json.value("type", std::string("dynamic"));
		const auto type = std::ranges::find(kBodyTypes, name, [](const auto &entry) { return entry.first; });
		if (type == kBodyTypes.end())
			throw std::runtime_error("unknown body type \"" + name + "\"");

		return {.type = type->second,
				.velocity = ReadVector(json, "velocity", {0.f, 0.f}),
				.gravityScale = json.value("gravityScale", 1.f),
				.isRotationFixed = json.value("fixedRotation", true)};
	}

	leth::BoxCollider2D ReadCollider(const Json &json, Vector2 defaultSize)
	{
		CheckKeys(json, {"size", "offset", "friction", "restitution", "trigger"});

		return {.size = ReadSize(json, "size", defaultSize),
				.offset = ReadVector(json, "offset", {0.f, 0.f}),
				.friction = json.value("friction", 0.f),
				.restitution = json.value("restitution", 0.f),
				.isTrigger = json.value("trigger", false)};
	}

	void ReadEntity(leth::Scene2D &scene, const Json &json)
	{
		CheckKeys(json, {"name", "position", "rotation", "tilemap", "sprite", "body", "collider", "changeScene", "script"});

		entt::registry &registry = scene.GetRegistry();
		const entt::entity entity =
			scene.CreateEntity(json.value("name", std::string()), ReadVector(json, "position", {0.f, 0.f}));
		registry.get<leth::Transform2D>(entity).rotation =
			json.value("rotation", 0.f) * std::numbers::pi_v<float> / 180.f;

		if (json.contains("tilemap"))
		{
			if (json.contains("collider") || json.contains("body"))
				throw std::runtime_error("a tilemap cannot have \"collider\" or \"body\"");

			const Json &tileMap = json.at("tilemap");
			CheckKeys(tileMap, {"map", "layer"});

			const auto map = tileMap.at("map").get<std::string>();
			if (!scene.AddTileMap(entity, map, tileMap.value("layer", 0)))
				throw std::runtime_error("failed to load the tilemap " + map);
		}

		Vector2 size{0.f, 0.f};
		if (json.contains("sprite"))
			size = registry.emplace<leth::Sprite2D>(entity, ReadSprite(scene, json.at("sprite"))).size;

		if (json.contains("body"))
		{
			if (!json.contains("collider"))
				throw std::runtime_error("\"body\" requires \"collider\"");
			registry.emplace<leth::RigidBody2D>(entity, ReadBody(json.at("body")));
		}

		if (json.contains("collider"))
			registry.emplace<leth::BoxCollider2D>(entity, ReadCollider(json.at("collider"), size));

		if (json.contains("changeScene"))
		{
			const auto *collider = registry.try_get<leth::BoxCollider2D>(entity);
			if (!collider || !collider->isTrigger)
				throw std::runtime_error("\"changeScene\" requires a collider with \"trigger\": true");
			registry.emplace<leth::SceneTrigger2D>(entity, json.at("changeScene").get<std::string>());
		}

		if (json.contains("script"))
		{
			const auto script = json.at("script").get<std::string>();
			if (!scene.AddScript(entity, script))
				throw std::runtime_error(scene.GetScriptError().empty() ? "failed to load the script " + script
																		: scene.GetScriptError());
		}
	}

	void ReadScene(leth::Scene2D &scene, const Json &json)
	{
		CheckKeys(json, {"camera", "gravity", "entities"});

		if (json.contains("camera"))
		{
			const Json &camera = json.at("camera");
			CheckKeys(camera, {"position", "zoom"});

			scene.GetCamera() = {.position = ReadVector(camera, "position", {0.f, 0.f}),
								 .zoom = camera.value("zoom", 1.f)};
			if (scene.GetCamera().zoom <= 0.f)
				throw std::runtime_error("\"zoom\" must be greater than zero");
		}

		scene.SetGravity(ReadVector(json, "gravity", {0.f, 0.f}));

		if (!json.contains("entities"))
			return;

		std::size_t index = 0;
		for (const Json &entity : json.at("entities").get_ref<const Json::array_t &>())
		{
			try
			{
				ReadEntity(scene, entity);
			}
			catch (const std::exception &error)
			{
				throw std::runtime_error("entity " + std::to_string(index) + ": " + error.what());
			}
			++index;
		}
	}
} // namespace

namespace leth
{
	std::unique_ptr<Scene2D> SceneLoader::Load(const VirtualFileSystem &vfs, ARHIDriver &rhi, const InputEvents &input, std::string_view path,
											   std::string &error)
	{
		try
		{
			const auto file = vfs.Read(path);
			if (!file)
				throw std::runtime_error("the file was not found");

			auto scene = std::make_unique<Scene2D>(vfs, rhi, input);
			ReadScene(*scene, Json::parse(file->GetText()));

			LETH_CORE_INFO("[Scene] Loaded {}.", path);
			return scene;
		}
		catch (const std::exception &exception)
		{
			error = "Failed to load " + std::string(path) + ": " + exception.what();
			LETH_CORE_ERROR("[Scene] {}", error);
			return nullptr;
		}
	}
} // namespace leth
