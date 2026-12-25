#include <algorithm>
#include <utility>

#include <entt/meta/resolve.hpp>

#include <imgui.h>
#include <imgui_stdlib.h>

#include <ImageAsset.hpp>
#include <Lethian/Core/Assets/SceneLoader.hpp>
#include <Lethian/Core/Assets/TileAssets.hpp>

#include "../Editor/Inspector.hpp"
#include "../Editor/SceneDocument.hpp"
#include "ScenePanel.hpp"
#include "TileSetPanel.hpp"

namespace
{
	constexpr ImVec4 kErrorColor(1.f, 0.4f, 0.4f, 1.f);
	constexpr std::uint32_t kNewMapWidth = 32;
	constexpr std::uint32_t kNewMapHeight = 18;
	constexpr std::uint32_t kNewTileSize = 16;

	std::string GetStem(std::string_view path)
	{
		path = path.substr(path.find_last_of('/') + 1);
		return std::string(path.substr(0, path.rfind('.')));
	}
} // namespace

ScenePanel::ScenePanel(SceneDocument &document, Inspector &inspector, TileSetPanel &tileSetPanel)
	: m_Document(document), m_Inspector(inspector), m_TileSetPanel(tileSetPanel)
{
}

void ScenePanel::DrawHierarchy(const char *title)
{
	if (!ImGui::Begin(title))
	{
		ImGui::End();
		return;
	}

	leth::Scene2D *scene = m_Document.GetScene();
	if (!scene)
	{
		ImGui::TextDisabled("No scene.");
		ImGui::End();
		return;
	}

	if (ImGui::Button("+ Create"))
		ImGui::OpenPopup("Create");
	if (ImGui::BeginPopup("Create"))
	{
		DrawCreateMenu();
		ImGui::EndPopup();
	}

	if (ImGui::Selectable("Scene settings", m_Document.GetSelected() == entt::null))
		m_Document.Select(entt::null);
	ImGui::Separator();

	entt::registry &registry = scene->GetRegistry();
	for (const entt::entity entity : scene->GetEntities())
	{
		if (!registry.valid(entity))
			continue;

		const auto *name = registry.try_get<leth::Name>(entity);
		ImGui::PushID(static_cast<int>(entt::to_integral(entity)));
		const char *label = name && !name->value.empty() ? name->value.c_str() : "(unnamed)";
		if (ImGui::Selectable(label, entity == m_Document.GetSelected()))
			m_Document.Select(entity);

		bool isListChanged = false;
		if (ImGui::BeginPopupContextItem())
		{
			m_Document.Select(entity);
			if (ImGui::MenuItem("Duplicate", "Ctrl+D"))
			{
				DuplicateSelected();
				isListChanged = true;
			}
			if (ImGui::MenuItem("Delete", "Del"))
			{
				DeleteSelected();
				isListChanged = true;
			}
			ImGui::EndPopup();
		}
		ImGui::PopID();
		if (isListChanged)
			break;
	}

	ImGui::End();
}

void ScenePanel::DrawCreateMenu()
{
	leth::Scene2D &scene = *m_Document.GetScene();
	const Vector2 position = scene.GetCamera().position;

	if (ImGui::MenuItem("Empty entity"))
	{
		m_Document.Select(scene.CreateEntity("entity", position));
		m_Document.MarkChanged();
	}
	if (ImGui::MenuItem("Sprite"))
	{
		const entt::entity entity = scene.CreateEntity("sprite", position);
		auto &sprite = scene.GetRegistry().emplace<leth::Sprite2D>(entity);
		sprite.size = {static_cast<float>(kNewTileSize), static_cast<float>(kNewTileSize)};
		m_Document.Select(entity);
		m_Document.MarkChanged();
	}
	if (ImGui::MenuItem("Collider"))
	{
		const entt::entity entity = scene.CreateEntity("collider", position);
		scene.GetRegistry().emplace<leth::BoxCollider2D>(
			entity, Vector2{static_cast<float>(kNewTileSize), static_cast<float>(kNewTileSize)});
		m_Document.Select(entity);
		m_Document.MarkChanged();
	}
	if (ImGui::MenuItem("Tilemap"))
		CreateTileMap({0.f, 0.f});
}

void ScenePanel::CreateTileMap(Vector2 position)
{
	leth::Scene2D &scene = *m_Document.GetScene();
	const std::string &tileSetPath = m_TileSetPanel.GetPath();
	const auto tileSet = SceneDocument::IsNative(tileSetPath) ? scene.LoadTileSet(tileSetPath) : nullptr;

	leth::TileMap map;
	map.path = m_Document.MakePath("maps/map", leth::TileAssets::TileMapExtension);
	map.width = kNewMapWidth;
	map.height = kNewMapHeight;
	map.tileWidth = tileSet ? tileSet->tileWidth : kNewTileSize;
	map.tileHeight = tileSet ? tileSet->tileHeight : kNewTileSize;
	map.solidTiles.resize(static_cast<std::size_t>(map.width) * map.height);
	if (tileSet)
		map.tileSets.push_back(tileSet);
	map.AddLayer("Ground", 0);

	const std::string path = map.path;
	const entt::entity entity = scene.CreateEntity(GetStem(path), position);
	const bool isAdded = scene.StoreTileMap(std::move(map)) && scene.AddTileMap(entity, path);
	m_Document.Select(entity);
	m_Document.MarkChanged();
	if (!isAdded)
		m_Document.Revert();
}

void ScenePanel::CreateFromAsset(const std::string &path, Vector2 position)
{
	leth::Scene2D &scene = *m_Document.GetScene();
	entt::registry &registry = scene.GetRegistry();

	const bool isMap = path.ends_with(leth::TileAssets::TileMapExtension) || path.ends_with(".tmj");
	const bool isSheet = path.ends_with(leth::TileAssets::TileSetExtension) || path.ends_with(".tsj");
	const bool isScript = path.ends_with(".lua");
	if (!isMap && !isSheet && !isScript && !IsImagePath(path))
		return;

	const entt::entity entity = scene.CreateEntity(GetStem(path), position);
	if (isMap)
		registry.emplace<leth::TileMap2D>(entity, path);
	else if (isSheet)
		registry.emplace<leth::SpriteSheet2D>(entity, path);
	else if (isScript)
		registry.emplace<leth::Script2D>(entity, path);
	else
		registry.emplace<leth::Sprite2D>(entity).sources.albedo = path;

	m_Document.Select(entity);
	ApplyChanges(entity);
}

void ScenePanel::DuplicateSelected()
{
	const entt::entity selected = m_Document.GetSelected();
	if (selected == entt::null)
		return;

	const entt::entity copy = leth::SceneLoader::CopyEntity(*m_Document.GetScene(), selected);
	if (copy != entt::null)
	{
		m_Document.Select(copy);
		m_Document.MarkChanged();
	}
}

void ScenePanel::DeleteSelected()
{
	const entt::entity selected = m_Document.GetSelected();
	if (selected == entt::null)
		return;

	m_Document.GetScene()->DestroyEntity(selected);
	m_Document.Select(entt::null);
	m_Document.MarkChanged();
}

void ScenePanel::DrawInspector(const char *title)
{
	if (!ImGui::Begin(title))
	{
		ImGui::End();
		return;
	}

	if (!m_Error.empty())
		ImGui::TextColored(kErrorColor, "%s", m_Error.c_str());

	leth::Scene2D *scene = m_Document.GetScene();
	const entt::entity entity = m_Document.GetSelected();
	if (!scene)
	{
		ImGui::TextDisabled("No scene.");
	}
	else if (entity == entt::null)
	{
		DrawSceneSettings();
	}
	else
	{
		ImGui::PushID(static_cast<int>(entt::to_integral(entity)));
		ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x * 0.6f);
		for (auto &&[id, type] : entt::resolve(std::as_const(leth::Reflection::GetContext())))
		{
			const leth::ComponentInfo *info = type.custom();
			if (info && scene->GetRegistry().valid(entity) && info->has(scene->GetRegistry(), entity))
				DrawComponent(entity, type, *info);
		}
		ImGui::PopItemWidth();

		if (scene->GetRegistry().valid(entity))
			DrawAddComponent(entity);
		ImGui::PopID();
	}

	ImGui::End();
}

void ScenePanel::DrawSceneSettings()
{
	leth::Scene2D &scene = *m_Document.GetScene();
	leth::Camera2D &camera = scene.GetCamera();

	ImGui::TextUnformatted(m_Document.GetPath().c_str());
	ImGui::SeparatorText("Game camera");
	bool isChanged = ImGui::DragFloat2("Position", &camera.position.x);
	isChanged |= ImGui::DragFloat("Zoom", &camera.zoom, 0.05f, 0.05f, 64.f, "%.2f", ImGuiSliderFlags_AlwaysClamp);

	ImGui::SeparatorText("Physics");
	Vector2 gravity = scene.GetGravity();
	if (ImGui::DragFloat2("Gravity", &gravity.x))
	{
		scene.SetGravity(gravity);
		isChanged = true;
	}

	if (isChanged)
		m_Document.MarkChanged();
}

void ScenePanel::DrawComponent(entt::entity entity, const entt::meta_type &type, const leth::ComponentInfo &info)
{
	leth::Scene2D &scene = *m_Document.GetScene();
	entt::registry &registry = scene.GetRegistry();

	ImGui::PushID(type.name().data());
	bool isKept = true;
	const bool isOpen = ImGui::CollapsingHeader(type.name().data(), info.isRemovable ? &isKept : nullptr,
												ImGuiTreeNodeFlags_DefaultOpen);
	if (!isKept)
	{
		RemoveComponent(entity, type, info);
		ImGui::PopID();
		return;
	}

	if (isOpen)
	{
		const auto *sheet = registry.try_get<leth::SpriteSheet2D>(entity);
		const std::string sheetPath = sheet ? sheet->path : std::string();
		m_Inspector.SetClipSource(sheet ? sheet->sheet.get() : nullptr);

		const bool isSheetSprite = sheet && !sheetPath.empty() && type == entt::resolve<leth::Sprite2D>(leth::Reflection::GetContext());
		if (isSheetSprite)
			ImGui::TextDisabled("Sources and region come from the sprite sheet.");

		if (m_Inspector.DrawProperties(type.from_void(info.get(registry, entity))))
		{
			sheet = registry.try_get<leth::SpriteSheet2D>(entity);
			if (sheet && sheet->path != sheetPath)
			{
				if (auto *sprite = registry.try_get<leth::Sprite2D>(entity))
					sprite->size = {0.f, 0.f};
			}
			ApplyChanges(entity);
		}

		if (registry.valid(entity) && type == entt::resolve<leth::SpriteSheet2D>(leth::Reflection::GetContext()) &&
			!sheetPath.empty() && ImGui::Button("Open in tileset editor"))
			m_TileSetPanel.Open(sheetPath);

		if (type == entt::resolve<leth::BoxCollider2D>(leth::Reflection::GetContext()) &&
			registry.all_of<leth::Sprite2D>(m_Document.GetSelected()))
		{
			if (ImGui::Button("Fit to sprite"))
			{
				scene.FitCollider(m_Document.GetSelected());
				m_Document.MarkChanged();
			}
			ImGui::SetItemTooltip("Uses the box drawn on the sprite sheet frame, or the sprite size");
		}
	}
	ImGui::PopID();
}

bool ScenePanel::CanAdd(entt::entity entity, const entt::meta_type &type) const
{
	const entt::registry &registry = m_Document.GetScene()->GetRegistry();
	const entt::meta_ctx &context = leth::Reflection::GetContext();
	const bool isPhysics = type == entt::resolve<leth::BoxCollider2D>(context) ||
						   type == entt::resolve<leth::RigidBody2D>(context) ||
						   type == entt::resolve<leth::SceneTrigger2D>(context);

	if (isPhysics)
		return !registry.all_of<leth::TileMap2D>(entity);
	if (type == entt::resolve<leth::TileMap2D>(context))
		return !registry.any_of<leth::BoxCollider2D, leth::RigidBody2D, leth::SceneTrigger2D>(entity);
	return true;
}

void ScenePanel::DrawAddComponent(entt::entity entity)
{
	leth::Scene2D &scene = *m_Document.GetScene();
	entt::registry &registry = scene.GetRegistry();

	if (ImGui::Button("Add component", ImVec2(-1.f, 0.f)))
		ImGui::OpenPopup("AddComponent");
	if (!ImGui::BeginPopup("AddComponent"))
		return;

	for (auto &&[id, type] : entt::resolve(std::as_const(leth::Reflection::GetContext())))
	{
		const leth::ComponentInfo *info = type.custom();
		if (!info || info->has(registry, entity) || !ImGui::MenuItem(type.name().data(), nullptr, false, CanAdd(entity, type)))
			continue;

		info->add(registry, entity);
		if (type == entt::resolve<leth::BoxCollider2D>(leth::Reflection::GetContext()))
			scene.FitCollider(entity);
		ApplyChanges(entity);
	}
	ImGui::EndPopup();
}

void ScenePanel::RemoveComponent(entt::entity entity, const entt::meta_type &type, const leth::ComponentInfo &info)
{
	entt::registry &registry = m_Document.GetScene()->GetRegistry();
	const entt::meta_ctx &context = leth::Reflection::GetContext();

	info.remove(registry, entity);
	if (type == entt::resolve<leth::BoxCollider2D>(context))
		registry.remove<leth::RigidBody2D, leth::SceneTrigger2D>(entity);
	else if (type == entt::resolve<leth::Sprite2D>(context))
		registry.remove<leth::SpriteSheet2D>(entity);
	ApplyChanges(entity);
}

void ScenePanel::ApplyChanges(entt::entity entity)
{
	leth::Scene2D &scene = *m_Document.GetScene();
	entt::registry &registry = scene.GetRegistry();
	m_Error.clear();

	if (registry.any_of<leth::RigidBody2D, leth::SceneTrigger2D>(entity) && !registry.all_of<leth::BoxCollider2D>(entity))
		scene.FitCollider(entity);

	if (auto *collider = registry.try_get<leth::BoxCollider2D>(entity))
	{
		if (collider->size.x <= 0.f || collider->size.y <= 0.f)
			collider->size = {static_cast<float>(kNewTileSize), static_cast<float>(kNewTileSize)};
		if (registry.all_of<leth::SceneTrigger2D>(entity))
			collider->isTrigger = true;
	}

	if (const auto *tileMap = registry.try_get<leth::TileMap2D>(entity); tileMap && tileMap->map)
	{
		for (const auto &tileSet : std::vector(tileMap->map->tileSets))
		{
			if (SceneDocument::IsNative(tileSet->path))
				scene.RefreshTileSet(*tileSet);
		}
	}

	m_Document.MarkChanged();
	if (!scene.ResolveAssets(entity))
	{
		m_Error = "Failed to load the asset. Is it cooked?";
		m_Document.Revert();
		return;
	}

	if (auto *sprite = registry.try_get<leth::Sprite2D>(entity); sprite && (sprite->size.x <= 0.f || sprite->size.y <= 0.f))
		sprite->size = {static_cast<float>(kNewTileSize), static_cast<float>(kNewTileSize)};
}
