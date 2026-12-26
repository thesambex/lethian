#include "ViewportEditor.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <string>
#include <utility>

#include <imgui_internal.h>
#include <ImGuizmo.h>

#include "../Presentation/LayersPanel.hpp"
#include "../Presentation/ScenePanel.hpp"
#include "../Presentation/TileSetPanel.hpp"
#include "Inspector.hpp"
#include "SceneDocument.hpp"

namespace
{
	constexpr ImU32 kSelectionColor = IM_COL32(255, 160, 40, 255);
	constexpr ImU32 kBrushColor = IM_COL32(255, 220, 90, 255);
	constexpr ImU32 kBrushFill = IM_COL32(255, 220, 90, 50);
	constexpr ImU32 kEraseColor = IM_COL32(255, 90, 90, 255);
	constexpr ImU32 kHintColor = IM_COL32(255, 200, 90, 255);
	constexpr float kMinZoom = 0.1f;
	constexpr float kMaxZoom = 32.f;
	constexpr float kZoomStep = 1.15f;
	constexpr float kDepthScale = 0.001f;
	constexpr float kRotationSnap = 15.f;
	constexpr float kDefaultSnap = 16.f;
	constexpr float kMinSize = 1.f;

	Vector2 ToLocal(const leth::Transform2D &transform, Vector2 world)
	{
		const float x = world.x - transform.position.x;
		const float y = world.y - transform.position.y;
		const float sine = std::sin(transform.rotation);
		const float cosine = std::cos(transform.rotation);
		return {x * cosine + y * sine, y * cosine - x * sine};
	}

	bool IsInside(const leth::TileMap &map, int x, int y)
	{
		return x >= 0 && y >= 0 && x < static_cast<int>(map.width) && y < static_cast<int>(map.height);
	}

	std::size_t GetIndex(const leth::TileMap &map, int x, int y)
	{
		return static_cast<std::size_t>(y) * map.width + static_cast<std::size_t>(x);
	}
} // namespace

ViewportEditor::ViewportEditor(SceneDocument &document, ScenePanel &scenePanel, LayersPanel &layersPanel,
							   TileSetPanel &tileSetPanel)
	: m_Document(document), m_ScenePanel(scenePanel), m_LayersPanel(layersPanel), m_TileSetPanel(tileSetPanel)
{
}

void ViewportEditor::ResetCamera()
{
	m_IsCameraReady = false;
}

bool ViewportEditor::IsTileTool() const
{
	return m_Tool == Tool::Paint || m_Tool == Tool::Erase || m_Tool == Tool::Rectangle || m_Tool == Tool::Fill ||
		   m_Tool == Tool::Collision;
}

void ViewportEditor::DrawToolbar(bool isEditing)
{
	struct ToolInfo
	{
		Tool tool;
		const char *label;
		const char *tooltip;
	};

	constexpr std::array tools = {
		ToolInfo{Tool::Move, "Move", "Select and move (W)"},
		ToolInfo{Tool::Rotate, "Rotate", "Rotate (E)"},
		ToolInfo{Tool::Scale, "Scale", "Resize the sprite or collider (R)"},
		ToolInfo{Tool::Paint, "Paint", "Paint tiles (B)\nRight click erases, Alt+click picks, X/Y flip the brush"},
		ToolInfo{Tool::Erase, "Erase", "Erase tiles (N)"},
		ToolInfo{Tool::Rectangle, "Rect", "Fill a rectangle of tiles (U)"},
		ToolInfo{Tool::Fill, "Fill", "Flood fill (G)"},
		ToolInfo{Tool::Collision, "Solid", "Paint solid cells on the tilemap (C)\nRight click erases"},
		ToolInfo{Tool::Collider, "Collider", "Drag a box to set the collider of the selected entity (V)\n"
											 "With nothing selected, creates a new collider"}};

	ImGui::BeginDisabled(!isEditing);
	for (const ToolInfo &info : tools)
	{
		const bool isActive = info.tool == m_Tool;
		if (isActive)
			ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
		if (ImGui::Button(info.label))
			m_Tool = info.tool;
		if (isActive)
			ImGui::PopStyleColor();
		ImGui::SetItemTooltip("%s", info.tooltip);
		ImGui::SameLine();
	}

	ImGui::Checkbox("Snap", &m_IsSnapping);
	ImGui::SetItemTooltip("Snap to the tile grid (hold Ctrl to invert)");
	ImGui::SameLine();
	if (ImGui::Button("Reset view"))
		ResetCamera();
	ImGui::EndDisabled();

	ImGui::SameLine();
	if (ImGui::Button("Debug layers"))
		ImGui::OpenPopup("DebugLayers");
	if (ImGui::BeginPopup("DebugLayers"))
	{
		m_Overlay.DrawMenu();
		ImGui::EndPopup();
	}
}

void ViewportEditor::Draw(leth::Scene2D &scene, ImVec2 origin, ImVec2 size, bool isEditing, bool isHovered)
{
	if (!isEditing)
	{
		m_IsStroke = false;
		m_IsDrawingCollider = false;
	}
	else if (!m_IsCameraReady)
	{
		m_Camera = scene.GetCamera();
		m_IsCameraReady = true;
	}

	const ViewTransform view{.origin = origin, .size = size, .camera = isEditing ? m_Camera : scene.GetCamera()};
	if (view.camera.zoom <= 0.f)
		return;

	ImDrawList *drawList = ImGui::GetWindowDrawList();
	drawList->PushClipRect(origin, ImVec2(origin.x + size.x, origin.y + size.y), true);
	m_Overlay.Draw(scene, view, m_Document.GetRevision(), isEditing);

	if (isEditing)
	{
		m_Hint = nullptr;
		HandleDrop(view);
		if (isHovered && !ImGui::GetIO().WantTextInput)
			HandleShortcuts();

		if (IsTileTool())
			EditTiles(view, isHovered);
		else if (m_Tool == Tool::Collider)
			EditCollider(view, isHovered);
		else if (!DrawGizmo(view) && isHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
			Pick(view);
		DrawSelection(view);

		if (m_Hint)
			drawList->AddText(ImVec2(origin.x + 8.f, origin.y + 8.f), kHintColor, m_Hint);
	}

	drawList->PopClipRect();

	if (isEditing)
		HandleCamera(view, isHovered);
}

void ViewportEditor::HandleShortcuts()
{
	const ImGuiIO &io = ImGui::GetIO();
	if (io.KeyCtrl || ImGuizmo::IsUsing() || m_IsStroke)
		return;

	constexpr std::array shortcuts = {
		std::pair{ImGuiKey_W, Tool::Move},		std::pair{ImGuiKey_E, Tool::Rotate}, std::pair{ImGuiKey_R, Tool::Scale},
		std::pair{ImGuiKey_B, Tool::Paint},		std::pair{ImGuiKey_N, Tool::Erase},	 std::pair{ImGuiKey_U, Tool::Rectangle},
		std::pair{ImGuiKey_G, Tool::Fill},		std::pair{ImGuiKey_C, Tool::Collision},
		std::pair{ImGuiKey_V, Tool::Collider}};
	for (const auto &[key, tool] : shortcuts)
	{
		if (ImGui::IsKeyPressed(key, false))
			m_Tool = tool;
	}

	if (!m_TileSetPanel.GetBrush().IsEmpty())
	{
		if (ImGui::IsKeyPressed(ImGuiKey_X, false))
			m_TileSetPanel.GetBrush().FlipHorizontally();
		if (ImGui::IsKeyPressed(ImGuiKey_Y, false))
			m_TileSetPanel.GetBrush().FlipVertically();
	}

	const entt::entity selected = m_Document.GetSelected();
	if (selected != entt::null && ImGui::IsKeyPressed(ImGuiKey_F, false))
	{
		const auto &registry = m_Document.GetScene()->GetRegistry();
		m_Camera.position = registry.get<leth::Transform2D>(selected).position;
	}
}

void ViewportEditor::HandleCamera(const ViewTransform &view, bool isHovered)
{
	const ImGuiIO &io = ImGui::GetIO();
	if (isHovered && ImGui::IsMouseDragging(ImGuiMouseButton_Middle, 0.f))
	{
		m_Camera.position.x -= io.MouseDelta.x / m_Camera.zoom;
		m_Camera.position.y -= io.MouseDelta.y / m_Camera.zoom;
	}

	if (!isHovered || io.MouseWheel == 0.f)
		return;

	const Vector2 anchor = view.ToWorld(io.MousePos);
	const float zoom = std::clamp(m_Camera.zoom * std::pow(kZoomStep, io.MouseWheel), kMinZoom, kMaxZoom);
	const float ratio = m_Camera.zoom / zoom;
	m_Camera.position = {anchor.x + (m_Camera.position.x - anchor.x) * ratio,
						 anchor.y + (m_Camera.position.y - anchor.y) * ratio};
	m_Camera.zoom = zoom;
}

void ViewportEditor::HandleDrop(const ViewTransform &view)
{
	const ImRect bounds(view.origin, ImVec2(view.origin.x + view.size.x, view.origin.y + view.size.y));
	if (!ImGui::BeginDragDropTargetCustom(bounds, ImGui::GetID("ViewportDrop")))
		return;

	if (const ImGuiPayload *payload = ImGui::AcceptDragDropPayload(Inspector::AssetPayload))
	{
		const std::string path(static_cast<const char *>(payload->Data), static_cast<std::size_t>(payload->DataSize));
		const bool isMap = path.ends_with(".tilemap") || path.ends_with(".tmj");
		m_ScenePanel.CreateFromAsset(path, isMap ? Vector2{0.f, 0.f} : Snap(view.ToWorld(ImGui::GetMousePos())));
	}
	ImGui::EndDragDropTarget();
}

bool ViewportEditor::DrawGizmo(const ViewTransform &view)
{
	const entt::entity entity = m_Document.GetSelected();
	if (entity == entt::null)
		return false;

	entt::registry &registry = m_Document.GetScene()->GetRegistry();
	auto &transform = registry.get<leth::Transform2D>(entity);
	auto *sprite = registry.try_get<leth::Sprite2D>(entity);
	auto *collider = registry.try_get<leth::BoxCollider2D>(entity);
	const bool isTileMap = registry.all_of<leth::TileMap2D>(entity);

	Vector2 *size = sprite ? &sprite->size : collider ? &collider->size : nullptr;
	if ((m_Tool == Tool::Scale && !size) || (m_Tool == Tool::Rotate && isTileMap))
	{
		m_Hint = m_Tool == Tool::Scale ? "The selected entity has no size." : "Tilemaps cannot be rotated.";
		return false;
	}

	const Vector2 offset = view.GetOffset();
	const float scaleX = 2.f * view.camera.zoom / view.size.x;
	const float scaleY = 2.f * view.camera.zoom / view.size.y;
	constexpr std::array viewMatrix = {1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f};
	const std::array projection = {scaleX,
								   0.f,
								   0.f,
								   0.f,
								   0.f,
								   -scaleY,
								   0.f,
								   0.f,
								   0.f,
								   0.f,
								   kDepthScale,
								   0.f,
								   2.f * offset.x / view.size.x - 1.f,
								   1.f - 2.f * offset.y / view.size.y,
								   0.5f,
								   1.f};

	const float sine = std::sin(transform.rotation);
	const float cosine = std::cos(transform.rotation);
	const Vector2 scale = m_Tool == Tool::Scale ? *size : Vector2{1.f, 1.f};
	std::array matrix = {cosine * scale.x, sine * scale.x, 0.f, 0.f, -sine * scale.y, cosine * scale.y, 0.f, 0.f,
						 0.f,			   0.f,			   1.f, 0.f, transform.position.x, transform.position.y, 0.f, 1.f};

	ImGuizmo::OPERATION operation = ImGuizmo::TRANSLATE_X | ImGuizmo::TRANSLATE_Y;
	if (m_Tool == Tool::Rotate)
		operation = ImGuizmo::ROTATE_Z;
	else if (m_Tool == Tool::Scale)
		operation = ImGuizmo::SCALE_X | ImGuizmo::SCALE_Y;

	ImGuizmo::SetOrthographic(true);
	ImGuizmo::SetDrawlist(ImGui::GetWindowDrawList());
	ImGuizmo::SetRect(view.origin.x, view.origin.y, view.size.x, view.size.y);
	ImGuizmo::PushID(static_cast<int>(entt::to_integral(entity)));

	const bool isSnapping = m_IsSnapping != ImGui::GetIO().KeyCtrl;
	const bool isChanged = ImGuizmo::Manipulate(viewMatrix.data(), projection.data(), operation,
												m_Tool == Tool::Move ? ImGuizmo::WORLD : ImGuizmo::LOCAL, matrix.data(), nullptr,
												m_Tool == Tool::Rotate && isSnapping ? &kRotationSnap : nullptr);
	const bool isBusy = ImGuizmo::IsUsing() || ImGuizmo::IsOver();
	ImGuizmo::PopID();

	if (!isChanged)
		return isBusy;

	if (m_Tool == Tool::Move)
		transform.position = Snap({matrix[12], matrix[13]});
	else if (m_Tool == Tool::Rotate)
		transform.rotation = std::atan2(matrix[1], matrix[0]);
	else
	{
		const Vector2 snap = isSnapping ? GetSnapSize() : Vector2{kMinSize, kMinSize};
		const auto round = [](float value, float step) { return std::max(std::round(value / step) * step, kMinSize); };
		*size = {round(std::hypot(matrix[0], matrix[1]), snap.x), round(std::hypot(matrix[4], matrix[5]), snap.y)};
	}

	m_Document.MarkChanged();
	return true;
}

void ViewportEditor::DrawSelection(const ViewTransform &view) const
{
	const entt::entity entity = m_Document.GetSelected();
	if (entity == entt::null)
		return;

	const entt::registry &registry = m_Document.GetScene()->GetRegistry();
	Rect2D bounds;
	if (!DebugOverlay::GetLocalBounds(registry, entity, bounds))
		return;

	leth::Transform2D transform = registry.get<leth::Transform2D>(entity);
	if (registry.all_of<leth::TileMap2D>(entity))
		transform.rotation = 0.f;
	DebugOverlay::DrawBox(*ImGui::GetWindowDrawList(), view, transform, bounds, kSelectionColor, 0, 2.f);
}

void ViewportEditor::Pick(const ViewTransform &view)
{
	const Vector2 position = view.ToWorld(ImGui::GetMousePos());
	const entt::registry &registry = m_Document.GetScene()->GetRegistry();

	entt::entity picked = entt::null;
	float area = std::numeric_limits<float>::max();
	for (const entt::entity entity : m_Document.GetScene()->GetEntities())
	{
		Rect2D bounds;
		if (!registry.valid(entity) || !DebugOverlay::GetLocalBounds(registry, entity, bounds))
			continue;

		leth::Transform2D transform = registry.get<leth::Transform2D>(entity);
		if (registry.all_of<leth::TileMap2D>(entity))
			transform.rotation = 0.f;

		const Vector2 local = ToLocal(transform, position);
		const float size = bounds.size.x * bounds.size.y;
		if (size <= area && local.x >= bounds.position.x && local.y >= bounds.position.y &&
			local.x < bounds.position.x + bounds.size.x && local.y < bounds.position.y + bounds.size.y)
		{
			picked = entity;
			area = size;
		}
	}
	m_Document.Select(picked);
}

void ViewportEditor::EditTiles(const ViewTransform &view, bool isHovered)
{
	leth::TileMap *map = m_LayersPanel.GetTileMap();
	if (!map)
	{
		m_IsStroke = false;
		m_Hint = "Select an entity with a tilemap to use this tool.";
		return;
	}
	if (!SceneDocument::IsNative(map->path))
	{
		m_IsStroke = false;
		m_Hint = "This map comes from Tiled. Convert it to .tilemap in the Layers panel.";
		return;
	}

	leth::TileLayer *layer = m_Tool == Tool::Collision ? nullptr : m_LayersPanel.GetActiveLayer();
	const TileBrush &brush = m_TileSetPanel.GetBrush();
	const bool isBrushTool = m_Tool == Tool::Paint || m_Tool == Tool::Rectangle || m_Tool == Tool::Fill;
	if (m_Tool != Tool::Collision && !layer)
	{
		m_IsStroke = false;
		m_Hint = "Add a layer to the tilemap first.";
		return;
	}

	const ImGuiIO &io = ImGui::GetIO();
	if (isBrushTool && brush.IsEmpty() && !io.KeyAlt)
		m_Hint = "Select tiles in the Tileset panel (right click still erases).";

	const auto &transform = m_Document.GetScene()->GetRegistry().get<leth::Transform2D>(m_Document.GetSelected());
	const auto tileWidth = static_cast<float>(map->tileWidth);
	const auto tileHeight = static_cast<float>(map->tileHeight);
	const ImVec2 cursor(std::clamp(io.MousePos.x, view.origin.x, view.origin.x + view.size.x),
						std::clamp(io.MousePos.y, view.origin.y, view.origin.y + view.size.y));
	const Vector2 mouse = view.ToWorld(cursor);
	Cell cell{.x = static_cast<int>(std::floor((mouse.x - transform.position.x) / tileWidth)),
					.y = static_cast<int>(std::floor((mouse.y - transform.position.y) / tileHeight))};

	const bool isLeftClicked = isHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
	const bool isRightClicked = isHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right);

	if (!m_IsStroke && layer && io.KeyAlt && isLeftClicked)
	{
		PickTile(*map, *layer, cell);
		return;
	}

	if (!m_IsStroke && (isLeftClicked || isRightClicked))
	{
		const bool isErasing = isRightClicked || m_Tool == Tool::Erase;
		if (isErasing || m_Tool == Tool::Collision || PrepareBrush(*map, *layer))
		{
			m_IsErasing = isErasing;
			m_StrokeStart = cell;
			m_StrokeLast = cell;

			if (m_Tool == Tool::Fill && !isErasing)
				FillRegion(*map, *layer, cell);
			else
				m_IsStroke = true;
		}
	}

	const bool isRectangle = m_Tool == Tool::Rectangle;
	if (m_IsStroke)
	{
		const bool isDown = ImGui::IsMouseDown(ImGuiMouseButton_Left) || ImGui::IsMouseDown(ImGuiMouseButton_Right);
		if (!isRectangle)
		{
			if (isHovered && !m_IsErasing)
			{
				const int width = layer ? static_cast<int>(brush.width) : 1;
				const int height = layer ? static_cast<int>(brush.height) : 1;
				GrowMap(*map, {.x = std::min(m_StrokeLast.x, cell.x), .y = std::min(m_StrokeLast.y, cell.y)},
						{.x = std::max(m_StrokeLast.x, cell.x) + width - 1,
						 .y = std::max(m_StrokeLast.y, cell.y) + height - 1},
						cell);
			}
			if (isHovered)
				PaintLine(*map, layer, m_StrokeLast, cell, m_IsErasing);
			m_StrokeLast = cell;
		}
		else if (!isDown)
		{
			if (!m_IsErasing)
				GrowMap(*map, {.x = std::min(m_StrokeStart.x, cell.x), .y = std::min(m_StrokeStart.y, cell.y)},
						{.x = std::max(m_StrokeStart.x, cell.x), .y = std::max(m_StrokeStart.y, cell.y)}, cell);

			const int left = std::max(std::min(m_StrokeStart.x, cell.x), 0);
			const int top = std::max(std::min(m_StrokeStart.y, cell.y), 0);
			const int right = std::min(std::max(m_StrokeStart.x, cell.x), static_cast<int>(map->width) - 1);
			const int bottom = std::min(std::max(m_StrokeStart.y, cell.y), static_cast<int>(map->height) - 1);
			for (int y = top; y <= bottom; ++y)
			{
				for (int x = left; x <= right; ++x)
					layer->tiles[GetIndex(*map, x, y)] =
						m_IsErasing ? leth::Tile{} : brush.Get(x - m_StrokeStart.x, y - m_StrokeStart.y);
			}
			m_Document.MarkChanged();
		}
		if (!isDown)
			m_IsStroke = false;
	}

	if (!isHovered && !m_IsStroke)
		return;

	Cell first = cell;
	Cell last = cell;
	if (isRectangle && m_IsStroke)
	{
		first = {.x = std::min(m_StrokeStart.x, cell.x), .y = std::min(m_StrokeStart.y, cell.y)};
		last = {.x = std::max(m_StrokeStart.x, cell.x), .y = std::max(m_StrokeStart.y, cell.y)};
	}
	else if (m_Tool == Tool::Paint && !m_IsErasing && !brush.IsEmpty())
		last = {.x = cell.x + static_cast<int>(brush.width) - 1, .y = cell.y + static_cast<int>(brush.height) - 1};

	const Rect2D highlight{.position = {static_cast<float>(first.x) * tileWidth, static_cast<float>(first.y) * tileHeight},
						   .size = {static_cast<float>(last.x - first.x + 1) * tileWidth,
									static_cast<float>(last.y - first.y + 1) * tileHeight}};
	const bool isErase = m_Tool == Tool::Erase || (m_IsStroke && m_IsErasing);
	DebugOverlay::DrawBox(*ImGui::GetWindowDrawList(), view, {.position = transform.position}, highlight,
						  isErase ? kEraseColor : kBrushColor, isErase ? 0 : kBrushFill, 2.f);
}

bool ViewportEditor::PrepareBrush(leth::TileMap &map, leth::TileLayer &layer)
{
	const TileBrush &brush = m_TileSetPanel.GetBrush();
	if (brush.IsEmpty())
		return false;

	const leth::TileSet *current = map.GetTileSet(layer);
	if (current && current->path == brush.tileSet)
		return true;

	if (std::ranges::any_of(layer.tiles, [](const leth::Tile &tile) { return tile.id != 0; }))
	{
		m_Hint = "The active layer uses another tileset. Add a new layer for this one.";
		return false;
	}

	auto tileSet = std::ranges::find(map.tileSets, brush.tileSet, [](const auto &entry) { return entry->path; });
	if (tileSet == map.tileSets.end())
	{
		auto loaded = m_Document.GetScene()->LoadTileSet(brush.tileSet);
		if (!loaded)
			return false;
		map.tileSets.push_back(std::move(loaded));
		tileSet = map.tileSets.end() - 1;
	}

	layer.tileSet = static_cast<std::uint32_t>(tileSet - map.tileSets.begin());
	m_Document.MarkChanged();
	return m_Document.GetScene()->ResolveAssets(m_Document.GetSelected());
}

void ViewportEditor::GrowMap(leth::TileMap &map, Cell first, Cell last, Cell &cell)
{
	const int left = std::max(-first.x, 0);
	const int top = std::max(-first.y, 0);
	const int width = std::max(static_cast<int>(map.width), last.x + 1) + left;
	const int height = std::max(static_cast<int>(map.height), last.y + 1) + top;
	if (width == static_cast<int>(map.width) && height == static_cast<int>(map.height))
		return;

	constexpr int maxSize = leth::TileMap::MaxSize;
	if (width > maxSize || height > maxSize)
	{
		m_Hint = "The tilemap reached its maximum size.";
		return;
	}

	map.Resize(static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height), static_cast<std::uint32_t>(left),
			   static_cast<std::uint32_t>(top));

	for (const auto [entity, transform, tileMap] :
		 m_Document.GetScene()->GetRegistry().view<leth::Transform2D, const leth::TileMap2D>().each())
	{
		if (tileMap.map.get() != &map)
			continue;
		transform.position.x -= static_cast<float>(left) * static_cast<float>(map.tileWidth);
		transform.position.y -= static_cast<float>(top) * static_cast<float>(map.tileHeight);
	}

	for (Cell *shifted : {&cell, &m_StrokeStart, &m_StrokeLast})
	{
		shifted->x += left;
		shifted->y += top;
	}
	m_Document.MarkChanged();
}

void ViewportEditor::PaintLine(leth::TileMap &map, leth::TileLayer *layer, Cell from, Cell to, bool isErasing)
{
	const int deltaX = std::abs(to.x - from.x);
	const int deltaY = std::abs(to.y - from.y);
	const int steps = std::max(deltaX, deltaY);
	for (int i = 0; i <= steps; ++i)
	{
		const float progress = steps == 0 ? 0.f : static_cast<float>(i) / static_cast<float>(steps);
		PaintCell(map, layer,
				  {.x = from.x + static_cast<int>(std::lround(static_cast<float>(to.x - from.x) * progress)),
				   .y = from.y + static_cast<int>(std::lround(static_cast<float>(to.y - from.y) * progress))},
				  isErasing);
	}
}

void ViewportEditor::PaintCell(leth::TileMap &map, leth::TileLayer *layer, Cell cell, bool isErasing)
{
	if (!layer)
	{
		if (!IsInside(map, cell.x, cell.y))
			return;

		map.solidTiles.resize(static_cast<std::size_t>(map.width) * map.height);
		const std::size_t index = GetIndex(map, cell.x, cell.y);
		if (map.solidTiles[index] == isErasing)
		{
			map.solidTiles[index] = !isErasing;
			m_Document.MarkChanged();
		}
		return;
	}

	const TileBrush &brush = m_TileSetPanel.GetBrush();
	const int width = isErasing ? 1 : static_cast<int>(brush.width);
	const int height = isErasing ? 1 : static_cast<int>(brush.height);
	for (int y = cell.y; y < cell.y + height; ++y)
	{
		for (int x = cell.x; x < cell.x + width; ++x)
		{
			if (!IsInside(map, x, y))
				continue;

			const leth::Tile tile = isErasing ? leth::Tile{} : brush.Get(x - m_StrokeStart.x, y - m_StrokeStart.y);
			leth::Tile &target = layer->tiles[GetIndex(map, x, y)];
			if (target != tile)
			{
				target = tile;
				m_Document.MarkChanged();
			}
		}
	}
}

void ViewportEditor::FillRegion(leth::TileMap &map, leth::TileLayer &layer, Cell start)
{
	if (!IsInside(map, start.x, start.y))
		return;

	const TileBrush &brush = m_TileSetPanel.GetBrush();
	const leth::Tile source = layer.tiles[GetIndex(map, start.x, start.y)];
	std::vector<bool> visited(layer.tiles.size());
	std::vector<Cell> pending = {start};
	visited[GetIndex(map, start.x, start.y)] = true;

	while (!pending.empty())
	{
		const Cell cell = pending.back();
		pending.pop_back();
		layer.tiles[GetIndex(map, cell.x, cell.y)] = brush.Get(cell.x - start.x, cell.y - start.y);

		constexpr std::array neighbors = {Cell{1, 0}, Cell{-1, 0}, Cell{0, 1}, Cell{0, -1}};
		for (const Cell &step : neighbors)
		{
			const Cell next{.x = cell.x + step.x, .y = cell.y + step.y};
			if (!IsInside(map, next.x, next.y))
				continue;

			const std::size_t index = GetIndex(map, next.x, next.y);
			if (!visited[index] && layer.tiles[index] == source)
			{
				visited[index] = true;
				pending.push_back(next);
			}
		}
	}
	m_Document.MarkChanged();
}

void ViewportEditor::PickTile(const leth::TileMap &map, const leth::TileLayer &layer, Cell cell)
{
	const leth::TileSet *tileSet = map.GetTileSet(layer);
	if (!tileSet || !IsInside(map, cell.x, cell.y))
		return;

	const leth::Tile &tile = layer.tiles[GetIndex(map, cell.x, cell.y)];
	if (tile.id == 0)
		return;

	m_TileSetPanel.Open(tileSet->path);
	m_TileSetPanel.GetBrush() = {.tileSet = tileSet->path, .width = 1, .height = 1, .tiles = {tile}};
}

void ViewportEditor::EditCollider(const ViewTransform &view, bool isHovered)
{
	const entt::entity selected = m_Document.GetSelected();
	if (selected != entt::null && m_Document.GetScene()->GetRegistry().all_of<leth::TileMap2D>(selected))
	{
		m_IsDrawingCollider = false;
		m_Hint = "Use Solid to paint tilemap collision, or deselect to draw a new collider.";
		return;
	}

	const Vector2 position = Snap(view.ToWorld(ImGui::GetMousePos()));
	if (isHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
	{
		m_IsDrawingCollider = true;
		m_ColliderStart = position;
	}
	if (!m_IsDrawingCollider)
		return;

	if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
	{
		m_IsDrawingCollider = false;
		ApplyCollider(m_ColliderStart, position);
		return;
	}

	leth::Transform2D transform;
	if (selected != entt::null)
		transform = m_Document.GetScene()->GetRegistry().get<leth::Transform2D>(selected);
	const Vector2 start = ToLocal(transform, m_ColliderStart);
	const Vector2 end = ToLocal(transform, position);
	DebugOverlay::DrawBox(*ImGui::GetWindowDrawList(), view, transform,
						  {.position = {std::min(start.x, end.x), std::min(start.y, end.y)},
						   .size = {std::abs(end.x - start.x), std::abs(end.y - start.y)}},
						  kBrushColor, kBrushFill, 2.f);
}

void ViewportEditor::ApplyCollider(Vector2 start, Vector2 end)
{
	leth::Scene2D &scene = *m_Document.GetScene();
	entt::entity entity = m_Document.GetSelected();
	const bool isNew = entity == entt::null;

	leth::Transform2D transform;
	if (!isNew)
		transform = scene.GetRegistry().get<leth::Transform2D>(entity);

	const Vector2 first = ToLocal(transform, start);
	const Vector2 last = ToLocal(transform, end);
	const Vector2 size{std::abs(last.x - first.x), std::abs(last.y - first.y)};
	const Vector2 center{(first.x + last.x) * 0.5f, (first.y + last.y) * 0.5f};
	if (size.x < kMinSize || size.y < kMinSize)
		return;

	if (isNew)
		entity = scene.CreateEntity("collider", center);

	auto &collider = scene.GetRegistry().get_or_emplace<leth::BoxCollider2D>(entity);
	collider.size = size;
	collider.offset = isNew ? Vector2{0.f, 0.f} : center;
	m_Document.MarkChanged();
}

Vector2 ViewportEditor::GetSnapSize() const
{
	for (const auto &[path, map] : m_Document.GetScene()->GetTileMaps())
		return {static_cast<float>(map->tileWidth), static_cast<float>(map->tileHeight)};
	return {kDefaultSnap, kDefaultSnap};
}

Vector2 ViewportEditor::Snap(Vector2 position) const
{
	Vector2 step{0.5f, 0.5f};
	if (m_IsSnapping != ImGui::GetIO().KeyCtrl)
	{
		step = GetSnapSize();
		step = {step.x * 0.5f, step.y * 0.5f};
	}
	return {std::round(position.x / step.x) * step.x, std::round(position.y / step.y) * step.y};
}
