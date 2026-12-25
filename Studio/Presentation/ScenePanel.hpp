#pragma once

#include <string>

#include <Lethian/Core/Reflection/Reflection.hpp>
#include <Lethian/Core/Scene/2D/Scene2d.hpp>

class Inspector;
class SceneDocument;
class TileSetPanel;

class ScenePanel
{
public:
	ScenePanel(SceneDocument &document, Inspector &inspector, TileSetPanel &tileSetPanel);

	void DrawHierarchy(const char *title);
	void DrawInspector(const char *title);

	void CreateFromAsset(const std::string &path, Vector2 position);
	void CreateTileMap(Vector2 position);
	void DuplicateSelected();
	void DeleteSelected();

	[[nodiscard]] const std::string &GetError() const
	{
		return m_Error;
	}

private:
	void DrawCreateMenu();
	void DrawSceneSettings();
	void DrawComponent(entt::entity entity, const entt::meta_type &type, const leth::ComponentInfo &info);
	void DrawAddComponent(entt::entity entity);
	[[nodiscard]] bool CanAdd(entt::entity entity, const entt::meta_type &type) const;
	void RemoveComponent(entt::entity entity, const entt::meta_type &type, const leth::ComponentInfo &info);
	void ApplyChanges(entt::entity entity);

private:
	SceneDocument &m_Document;
	Inspector &m_Inspector;
	TileSetPanel &m_TileSetPanel;
	std::string m_Error;
};
