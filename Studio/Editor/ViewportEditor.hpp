#pragma once

#include <vector>

#include <imgui.h>

#include <Lethian/Core/Scene/2D/Camera2D.hpp>
#include <Lethian/Core/Scene/2D/Scene2d.hpp>

#include "DebugOverlay.hpp"
#include "ViewTransform.hpp"

class LayersPanel;
class SceneDocument;
class ScenePanel;
class TileSetPanel;

class ViewportEditor
{
public:
	ViewportEditor(SceneDocument &document, ScenePanel &scenePanel, LayersPanel &layersPanel,
				   TileSetPanel &tileSetPanel);

	void ResetCamera();
	void DrawToolbar(bool isEditing);
	void Draw(leth::Scene2D &scene, ImVec2 origin, ImVec2 size, bool isEditing, bool isHovered);

	[[nodiscard]] const leth::Camera2D &GetCamera() const
	{
		return m_Camera;
	}

private:
	enum class Tool
	{
		Move,
		Rotate,
		Scale,
		Paint,
		Erase,
		Rectangle,
		Fill,
		Collision,
		Collider
	};

	struct Cell
	{
		int x = 0;
		int y = 0;
	};

	void HandleShortcuts();
	void HandleCamera(const ViewTransform &view, bool isHovered);
	void HandleDrop(const ViewTransform &view);

	[[nodiscard]] bool DrawGizmo(const ViewTransform &view);
	void DrawSelection(const ViewTransform &view) const;
	void Pick(const ViewTransform &view);

	void EditTiles(const ViewTransform &view, bool isHovered);
	void GrowMap(leth::TileMap &map, Cell first, Cell last, Cell &cell);
	void PaintLine(leth::TileMap &map, leth::TileLayer *layer, Cell from, Cell to, bool isErasing);
	void PaintCell(leth::TileMap &map, leth::TileLayer *layer, Cell cell, bool isErasing);
	void FillRegion(leth::TileMap &map, leth::TileLayer &layer, Cell start);
	void PickTile(const leth::TileMap &map, const leth::TileLayer &layer, Cell cell);
	[[nodiscard]] bool PrepareBrush(leth::TileMap &map, leth::TileLayer &layer);

	void EditCollider(const ViewTransform &view, bool isHovered);
	void ApplyCollider(Vector2 start, Vector2 end);

	[[nodiscard]] bool IsTileTool() const;
	[[nodiscard]] Vector2 GetSnapSize() const;
	[[nodiscard]] Vector2 Snap(Vector2 position) const;

private:
	SceneDocument &m_Document;
	ScenePanel &m_ScenePanel;
	LayersPanel &m_LayersPanel;
	TileSetPanel &m_TileSetPanel;
	DebugOverlay m_Overlay;

	leth::Camera2D m_Camera{};
	bool m_IsCameraReady = false;
	Tool m_Tool = Tool::Move;
	bool m_IsSnapping = false;
	const char *m_Hint = nullptr;

	bool m_IsStroke = false;
	bool m_IsErasing = false;
	Cell m_StrokeStart{};
	Cell m_StrokeLast{};

	bool m_IsDrawingCollider = false;
	Vector2 m_ColliderStart{0.f, 0.f};
};
