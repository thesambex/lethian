#include "SceneLoader.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <numbers>
#include <stdexcept>
#include <utility>

#include "JsonText.hpp"

#include "../Filesystem/VirtualFileSystem.hpp"
#include "../Scene/2D/Scene2d.hpp"
#include "../Utils/Logger.hpp"

namespace
{
	using Json = nlohmann::json;
	using OrderedJson = nlohmann::ordered_json;

	constexpr float kDegrees = 180.f / std::numbers::pi_v<float>;
	constexpr std::uint32_t kWhite = 0xFFFFFFFF;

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

	leth::TextureSources ReadSources(const Json &json)
	{
		CheckKeys(json, {"albedo", "normal", "specular", "emissive"});

		leth::TextureSources sources;
		for (const leth::TextureSlotInfo &slot : leth::kTextureSlots)
			sources.*slot.path = json.value(slot.name, std::string());
		return sources;
	}

	std::uint32_t ReadColor(const Json &json)
	{
		const auto values = json.get<std::array<std::uint8_t, 4>>();
		return values[0] | values[1] << 8 | values[2] << 16 | static_cast<std::uint32_t>(values[3]) << 24;
	}

	void ReadSprite(leth::Scene2D &scene, entt::entity entity, const Json &json)
	{
		CheckKeys(json, {"image", "sources", "source", "sheet", "frame", "clip", "size", "color", "layer"});
		if (json.contains("image") + json.contains("sources") + json.contains("sheet") > 1)
			throw std::runtime_error("use only one of \"image\", \"sources\" and \"sheet\"");

		entt::registry &registry = scene.GetRegistry();
		auto &sprite = registry.emplace<leth::Sprite2D>(entity);
		sprite.layer = json.value("layer", 0);
		sprite.size = json.contains("size") ? ReadSize(json, "size", {0.f, 0.f}) : Vector2{0.f, 0.f};
		if (json.contains("color"))
			sprite.color = ReadColor(json.at("color"));

		if (json.contains("sheet"))
		{
			if (json.contains("source"))
				throw std::runtime_error("\"source\" cannot be used with \"sheet\"");
			registry.emplace<leth::SpriteSheet2D>(entity, json.at("sheet").get<std::string>(),
												  json.value("clip", std::string()), json.value("frame", 0u));
		}
		else if (json.contains("sources"))
			sprite.sources = ReadSources(json.at("sources"));
		else
			sprite.sources.albedo = json.value("image", std::string());

		if (json.contains("source"))
		{
			const auto source = json.at("source").get<std::array<float, 4>>();
			sprite.region = {.position = {source[0], source[1]}, .size = {source[2], source[3]}};
		}

		if (!scene.ResolveAssets(entity))
			throw std::runtime_error("failed to load the sprite images");

		const auto &resolved = registry.get<leth::Sprite2D>(entity);
		const Vector2 textureSize = resolved.textures.Get(leth::TextureSlot::Albedo).size;
		const Rect2D &region = resolved.region;
		if (json.contains("source") &&
			(region.position.x < 0.f || region.position.y < 0.f || region.IsEmpty() ||
			 region.position.x + region.size.x > textureSize.x || region.position.y + region.size.y > textureSize.y))
			throw std::runtime_error("\"source\" is outside of " + resolved.sources.albedo);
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

	leth::BoxCollider2D ReadCollider(const Json &json, const leth::BoxCollider2D &fitted)
	{
		CheckKeys(json, {"size", "offset", "friction", "restitution", "trigger"});

		return {.size = ReadSize(json, "size", fitted.size),
				.offset = ReadVector(json, "offset", json.contains("size") ? Vector2{0.f, 0.f} : fitted.offset),
				.friction = json.value("friction", 0.f),
				.restitution = json.value("restitution", 0.f),
				.isTrigger = json.value("trigger", false)};
	}

	entt::entity ReadEntity(leth::Scene2D &scene, const Json &json, bool isScriptLoaded)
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

		if (json.contains("sprite"))
			ReadSprite(scene, entity, json.at("sprite"));

		if (json.contains("body"))
		{
			if (!json.contains("collider"))
				throw std::runtime_error("\"body\" requires \"collider\"");
			registry.emplace<leth::RigidBody2D>(entity, ReadBody(json.at("body")));
		}

		if (json.contains("collider"))
		{
			scene.FitCollider(entity);
			auto &collider = registry.get<leth::BoxCollider2D>(entity);
			collider = ReadCollider(json.at("collider"), collider);
		}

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
			if (!isScriptLoaded)
				registry.emplace<leth::Script2D>(entity, script);
			else if (!scene.AddScript(entity, script))
				throw std::runtime_error(scene.GetScriptError().empty() ? "failed to load the script " + script
																		: scene.GetScriptError());
		}

		return entity;
	}

	void ReadScene(leth::Scene2D &scene, const Json &json, bool isScriptLoaded)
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
				ReadEntity(scene, entity, isScriptLoaded);
			}
			catch (const std::exception &error)
			{
				throw std::runtime_error("entity " + std::to_string(index) + ": " + error.what());
			}
			++index;
		}
	}

	OrderedJson WriteSprite(const leth::Sprite2D &sprite, const leth::SpriteSheet2D *sheet)
	{
		OrderedJson json = OrderedJson::object();
		if (sheet && !sheet->path.empty())
		{
			json["sheet"] = sheet->path;
			if (!sheet->clip.empty())
				json["clip"] = sheet->clip;
			json["frame"] = sheet->frame;
		}
		else
		{
			OrderedJson sources = OrderedJson::object();
			for (const leth::TextureSlotInfo &slot : leth::kTextureSlots)
			{
				if (const std::string &path = sprite.sources.*slot.path; !path.empty())
					sources[slot.name] = path;
			}

			if (sources.size() == 1 && sources.contains("albedo"))
				json["image"] = sprite.sources.albedo;
			else if (!sources.empty())
				json["sources"] = std::move(sources);

			if (!sprite.region.IsEmpty())
				json["source"] = {leth::ToJsonNumber(sprite.region.position.x),
								  leth::ToJsonNumber(sprite.region.position.y),
								  leth::ToJsonNumber(sprite.region.size.x), leth::ToJsonNumber(sprite.region.size.y)};
		}

		if (sprite.size.x > 0.f && sprite.size.y > 0.f)
			json["size"] = leth::ToJson(sprite.size);
		if (sprite.color != kWhite)
			json["color"] = {sprite.color & 0xFF, sprite.color >> 8 & 0xFF, sprite.color >> 16 & 0xFF,
							 sprite.color >> 24};
		if (sprite.layer != 0)
			json["layer"] = sprite.layer;
		return json;
	}

	OrderedJson WriteBody(const leth::RigidBody2D &body)
	{
		const auto type = std::ranges::find(kBodyTypes, body.type, [](const auto &entry) { return entry.second; });
		return {{"type", std::string(type->first)},
				{"velocity", leth::ToJson(body.velocity)},
				{"gravityScale", leth::ToJsonNumber(body.gravityScale)},
				{"fixedRotation", body.isRotationFixed}};
	}

	OrderedJson WriteCollider(const leth::BoxCollider2D &collider)
	{
		OrderedJson json = {{"size", leth::ToJson(collider.size)}};
		if (collider.offset.x != 0.f || collider.offset.y != 0.f)
			json["offset"] = leth::ToJson(collider.offset);
		if (collider.friction != 0.f)
			json["friction"] = leth::ToJsonNumber(collider.friction);
		if (collider.restitution != 0.f)
			json["restitution"] = leth::ToJsonNumber(collider.restitution);
		if (collider.isTrigger)
			json["trigger"] = true;
		return json;
	}

	OrderedJson WriteEntity(const entt::registry &registry, entt::entity entity)
	{
		OrderedJson json = OrderedJson::object();

		if (const auto *name = registry.try_get<leth::Name>(entity); name && !name->value.empty())
			json["name"] = name->value;

		if (const auto *transform = registry.try_get<leth::Transform2D>(entity))
		{
			json["position"] = leth::ToJson(transform->position);
			if (transform->rotation != 0.f)
				json["rotation"] = leth::ToJsonNumber(std::round(transform->rotation * kDegrees * 1000.f) / 1000.f);
		}

		if (const auto *tileMap = registry.try_get<leth::TileMap2D>(entity); tileMap && !tileMap->path.empty())
		{
			json["tilemap"] = {{"map", tileMap->path}};
			if (tileMap->layer != 0)
				json["tilemap"]["layer"] = tileMap->layer;
		}

		if (const auto *sprite = registry.try_get<leth::Sprite2D>(entity))
			json["sprite"] = WriteSprite(*sprite, registry.try_get<leth::SpriteSheet2D>(entity));
		if (const auto *body = registry.try_get<leth::RigidBody2D>(entity))
			json["body"] = WriteBody(*body);
		if (const auto *collider = registry.try_get<leth::BoxCollider2D>(entity))
			json["collider"] = WriteCollider(*collider);
		if (const auto *trigger = registry.try_get<leth::SceneTrigger2D>(entity))
			json["changeScene"] = trigger->scene;
		if (const auto *script = registry.try_get<leth::Script2D>(entity); script && !script->path.empty())
			json["script"] = script->path;

		return json;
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
			ReadScene(*scene, Json::parse(file->GetText()), true);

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

	bool SceneLoader::Read(Scene2D &scene, std::string_view text, std::string &error)
	{
		try
		{
			const Json json = Json::parse(text);
			scene.Clear();
			ReadScene(scene, json, false);
			return true;
		}
		catch (const std::exception &exception)
		{
			error = exception.what();
			LETH_CORE_ERROR("[Scene] {}", error);
			return false;
		}
	}

	std::string SceneLoader::Write(Scene2D &scene)
	{
		const Camera2D &camera = scene.GetCamera();
		OrderedJson json = {{"camera", {{"position", ToJson(camera.position)}, {"zoom", ToJsonNumber(camera.zoom)}}}};

		if (const Vector2 gravity = scene.GetGravity(); gravity.x != 0.f || gravity.y != 0.f)
			json["gravity"] = ToJson(gravity);

		json["entities"] = OrderedJson::array();
		for (const entt::entity entity : scene.GetEntities())
		{
			if (scene.GetRegistry().valid(entity))
				json["entities"].push_back(WriteEntity(scene.GetRegistry(), entity));
		}

		return ToJsonText(json);
	}

	entt::entity SceneLoader::CopyEntity(Scene2D &scene, entt::entity entity)
	{
		const std::size_t count = scene.GetEntities().size();
		try
		{
			return ReadEntity(scene, Json::parse(WriteEntity(scene.GetRegistry(), entity).dump()), false);
		}
		catch (const std::exception &exception)
		{
			LETH_CORE_ERROR("[Scene] Failed to copy the entity: {}", exception.what());
			if (scene.GetEntities().size() > count)
				scene.DestroyEntity(scene.GetEntities().back());
			return entt::null;
		}
	}
} // namespace leth
