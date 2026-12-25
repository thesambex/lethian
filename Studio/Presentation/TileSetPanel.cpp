#include <algorithm>
#include <cmath>
#include <utility>

#include <imgui.h>

#include <Lethian/Core/Scene/2D/Scene2d.hpp>

#include "../Editor/Inspector.hpp"
#include "../Editor/SceneDocument.hpp"
#include "TileSetPanel.hpp"

namespace
{
	constexpr ImU32 kGridColor = IM_COL32(255, 255, 255, 45);
	constexpr ImU32 kSelectionColor = IM_COL32(255, 200, 60, 255);
	constexpr ImU32 kSelectionFill = IM_COL32(255, 200, 60, 60);
	constexpr ImU32 kCollisionColor = IM_COL32(255, 80, 80, 255);
	constexpr ImU32 kCollisionFill = IM_COL32(255, 80, 80, 90);
	constexpr float kMinZoom = 0.25f;
	constexpr float kMaxZoom = 16.f;
	constexpr float kMinGridStep = 4.f;
	constexpr float kPreviewSize = 64.f;

	int GetTileAt(const leth::TileSet &tileSet, ImVec2 position)
	{
		if (tileSet.columns == 0 || tileSet.tileCount == 0)
			return -1;

		const auto stepX = static_cast<float>(tileSet.tileWidth + tileSet.spacing);
		const auto stepY = static_cast<float>(tileSet.tileHeight + tileSet.spacing);
		const int rows = static_cast<int>((tileSet.tileCount + tileSet.columns - 1) / tileSet.columns);
		const int column = static_cast<int>(std::floor((position.x - static_cast<float>(tileSet.margin)) / stepX));
		const int row = static_cast<int>(std::floor((position.y - static_cast<float>(tileSet.margin)) / stepY));
		if (column < 0 || row < 0 || column >= static_cast<int>(tileSet.columns) || row >= rows)
			return -1;
		return row * static_cast<int>(tileSet.columns) + column;
	}
} // namespace

TileSetPanel::TileSetPanel(leth::VkRHIDriver &rhi, const leth::VirtualFileSystem &vfs, SceneDocument &document,
						   Inspector &inspector)
	: m_Document(document), m_Inspector(inspector), m_Preview(rhi, vfs)
{
}

void TileSetPanel::Open(const std::string &path)
{
	if (path == m_Path)
		return;

	m_Path = path;
	m_Brush = {};
	m_SelectionStart = -1;
	m_SelectionEnd = -1;
	m_IsSelecting = false;
	m_CollisionTile = -1;
	m_ClipIndex = 0;
}

void TileSetPanel::Reload()
{
	m_Preview.Release();
}

void TileSetPanel::Release()
{
	m_Preview.Release();
}

void TileSetPanel::Draw(const char *title)
{
	if (!ImGui::Begin(title))
	{
		ImGui::End();
		return;
	}

	leth::Scene2D *scene = m_Document.GetScene();
	const auto tileSet = scene && !m_Path.empty() ? scene->LoadTileSet(m_Path) : nullptr;
	if (!tileSet)
	{
		if (scene && !m_Path.empty())
			Open({});
		ImGui::TextDisabled("Open a .tileset, or select an image and create one from Properties.");
		ImGui::End();
		return;
	}

	if (m_Preview.GetPath() != tileSet->sources.albedo)
		m_Preview.Load(tileSet->sources.albedo);

	const bool isNative = SceneDocument::IsNative(m_Path);
	DrawHeader(isNative);

	const float settingsWidth = std::max(ImGui::GetContentRegionAvail().x * 0.35f, 220.f);
	if (ImGui::BeginChild("##Settings", ImVec2(settingsWidth, 0.f), ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeX))
		DrawSettings(*tileSet, isNative);
	ImGui::EndChild();

	ImGui::SameLine();
	if (ImGui::BeginChild("##Canvas", ImVec2(0.f, 0.f), ImGuiChildFlags_Borders,
						  ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
		DrawCanvas(*tileSet, isNative);
	ImGui::EndChild();

	ImGui::End();
}

void TileSetPanel::DrawHeader(bool isNative)
{
	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted(m_Path.c_str());
	ImGui::SameLine();
	if (ImGui::RadioButton("Select", m_Mode == Mode::Select))
		m_Mode = Mode::Select;
	ImGui::SameLine();
	ImGui::BeginDisabled(!isNative);
	if (ImGui::RadioButton("Collision", m_Mode == Mode::Collision))
		m_Mode = Mode::Collision;
	ImGui::EndDisabled();
	ImGui::SetItemTooltip("Click: solid tile\nDrag: draw a box inside the tile\nRight click: clear the tile");

	ImGui::SameLine();
	ImGui::SetNextItemWidth(100.f);
	ImGui::SliderFloat("##Zoom", &m_Zoom, kMinZoom, kMaxZoom, "%.2fx", ImGuiSliderFlags_Logarithmic);

	if (!isNative)
	{
		m_Mode = Mode::Select;
		ImGui::SameLine();
		ImGui::TextDisabled("Tiled asset (read-only)");
	}
	else if (m_SelectionStart >= 0)
	{
		ImGui::SameLine();
		if (ImGui::Button("Use on entity"))
			ApplyFrame();
		ImGui::SetItemTooltip("Sets this sheet and frame on the selected entity");
	}
}

void TileSetPanel::DrawSettings(leth::TileSet &tileSet, bool isNative)
{
	ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
	ImGui::BeginDisabled(!isNative);
	if (m_Inspector.Draw(tileSet))
	{
		m_Document.GetScene()->RefreshTileSet(tileSet);
		m_Document.MarkChanged();
	}
	ImGui::Text("%u columns, %u tiles", tileSet.columns, tileSet.tileCount);
	DrawClips(tileSet);
	ImGui::EndDisabled();
	ImGui::PopItemWidth();
}

void TileSetPanel::DrawClips(leth::TileSet &tileSet)
{
	ImGui::SeparatorText("Animation");

	ImGui::BeginDisabled(m_SelectionStart < 0);
	if (ImGui::Button("Clip from selection"))
	{
		const auto first = static_cast<std::uint32_t>(std::min(m_SelectionStart, m_SelectionEnd));
		const auto last = static_cast<std::uint32_t>(std::max(m_SelectionStart, m_SelectionEnd));
		tileSet.clips.push_back({.name = "clip" + std::to_string(tileSet.clips.size() + 1),
								 .first = first,
								 .count = last - first + 1});
		m_ClipIndex = tileSet.clips.size() - 1;
		m_Document.MarkChanged();
	}
	ImGui::EndDisabled();

	if (tileSet.clips.empty())
		return;

	m_ClipIndex = std::min(m_ClipIndex, tileSet.clips.size() - 1);
	if (ImGui::BeginCombo("Preview", tileSet.clips[m_ClipIndex].name.c_str()))
	{
		for (std::size_t i = 0; i < tileSet.clips.size(); ++i)
		{
			ImGui::PushID(static_cast<int>(i));
			if (ImGui::Selectable(tileSet.clips[i].name.c_str(), i == m_ClipIndex))
				m_ClipIndex = i;
			ImGui::PopID();
		}
		ImGui::EndCombo();
	}

	const Rect2D frame = tileSet.GetTileRect(tileSet.clips[m_ClipIndex].GetFrame(static_cast<float>(ImGui::GetTime())));
	if (!m_Preview.IsValid() || frame.IsEmpty())
		return;

	const ImVec2 size = m_Preview.GetSize();
	const float scale = kPreviewSize / std::max(frame.size.x, frame.size.y);
	ImDrawList *drawList = ImGui::GetWindowDrawList();
	drawList->AddCallback(ImGui::GetPlatformIO().DrawCallback_SetSamplerNearest);
	ImGui::Image(m_Preview.GetId(), ImVec2(frame.size.x * scale, frame.size.y * scale),
				 ImVec2(frame.position.x / size.x, frame.position.y / size.y),
				 ImVec2((frame.position.x + frame.size.x) / size.x, (frame.position.y + frame.size.y) / size.y));
	drawList->AddCallback(ImGui::GetPlatformIO().DrawCallback_SetSamplerLinear);
}

void TileSetPanel::DrawCanvas(leth::TileSet &tileSet, bool isNative)
{
	if (!m_Preview.IsValid())
	{
		ImGui::TextDisabled("Choose an albedo image in Sources.");
		return;
	}

	const ImVec2 imageSize = m_Preview.GetSize();
	const ImVec2 origin = ImGui::GetCursorScreenPos();
	const ImVec2 canvasSize(imageSize.x * m_Zoom, imageSize.y * m_Zoom);
	ImDrawList *drawList = ImGui::GetWindowDrawList();

	ImGui::InvisibleButton("##Image", canvasSize, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
	const bool isHovered = ImGui::IsItemHovered();
	const bool isActive = ImGui::IsItemActive();

	drawList->AddCallback(ImGui::GetPlatformIO().DrawCallback_SetSamplerNearest);
	drawList->AddImage(m_Preview.GetId(), origin, ImVec2(origin.x + canvasSize.x, origin.y + canvasSize.y));
	drawList->AddCallback(ImGui::GetPlatformIO().DrawCallback_SetSamplerLinear);

	const ImVec2 mouse = ImGui::GetMousePos();
	const ImGuiIO &io = ImGui::GetIO();

	if (ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem))
	{
		if (ImGui::IsMouseDragging(ImGuiMouseButton_Middle, 0.f))
		{
			ImGui::SetScrollX(ImGui::GetScrollX() - io.MouseDelta.x);
			ImGui::SetScrollY(ImGui::GetScrollY() - io.MouseDelta.y);
		}

		if (io.MouseWheel != 0.f)
		{
			const float zoom = std::clamp(m_Zoom * std::pow(1.2f, io.MouseWheel), kMinZoom, kMaxZoom);
			const float ratio = zoom / m_Zoom;
			ImGui::SetScrollX(ImGui::GetScrollX() + (mouse.x - origin.x) * (ratio - 1.f));
			ImGui::SetScrollY(ImGui::GetScrollY() + (mouse.y - origin.y) * (ratio - 1.f));
			m_Zoom = zoom;
		}
	}

	const auto toScreen = [&](Vector2 position) {
		return ImVec2(origin.x + position.x * m_Zoom, origin.y + position.y * m_Zoom);
	};
	const auto getMax = [](const Rect2D &rect) {
		return Vector2{rect.position.x + rect.size.x, rect.position.y + rect.size.y};
	};
	const ImVec2 clipMin = drawList->GetClipRectMin();
	const ImVec2 clipMax = drawList->GetClipRectMax();

	if (static_cast<float>(std::min(tileSet.tileWidth, tileSet.tileHeight)) * m_Zoom >= kMinGridStep)
	{
		for (std::uint32_t i = 0; i < tileSet.tileCount; ++i)
		{
			const Rect2D rect = tileSet.GetTileRect(i);
			const ImVec2 min = toScreen(rect.position);
			const ImVec2 max = toScreen(getMax(rect));
			if (max.x >= clipMin.x && max.y >= clipMin.y && min.x <= clipMax.x && min.y <= clipMax.y)
				drawList->AddRect(min, max, kGridColor);
		}
	}

	for (const auto &[index, colliders] : tileSet.colliders)
	{
		const Rect2D tile = tileSet.GetTileRect(index);
		if (tile.IsEmpty())
			continue;

		for (const Rect2D &collider : colliders)
		{
			const Rect2D rect{.position = {tile.position.x + collider.position.x, tile.position.y + collider.position.y},
							  .size = collider.size};
			drawList->AddRectFilled(toScreen(rect.position), toScreen(getMax(rect)), kCollisionFill);
			drawList->AddRect(toScreen(rect.position), toScreen(getMax(rect)), kCollisionColor);
		}
	}

	if (m_Mode == Mode::Collision && isNative)
	{
		EditCollision(tileSet, origin, isHovered);
		return;
	}

	const int tile = GetTileAt(tileSet, ImVec2((mouse.x - origin.x) / m_Zoom, (mouse.y - origin.y) / m_Zoom));
	if (isHovered && tile >= 0 && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
	{
		m_SelectionStart = tile;
		m_IsSelecting = true;
	}
	if (m_IsSelecting && tile >= 0)
		SelectTiles(tileSet, tile);
	if (!isActive)
		m_IsSelecting = false;

	if (m_SelectionStart >= 0 && !m_Brush.IsEmpty())
	{
		const int columns = static_cast<int>(std::max(tileSet.columns, 1u));
		const int left = std::min(m_SelectionStart % columns, m_SelectionEnd % columns);
		const int top = std::min(m_SelectionStart / columns, m_SelectionEnd / columns);
		const int right = std::max(m_SelectionStart % columns, m_SelectionEnd % columns);
		const int bottom = std::max(m_SelectionStart / columns, m_SelectionEnd / columns);
		const ImVec2 min = toScreen(tileSet.GetTileRect(static_cast<std::uint32_t>(top * columns + left)).position);
		const ImVec2 max = toScreen(getMax(tileSet.GetTileRect(static_cast<std::uint32_t>(bottom * columns + right))));
		drawList->AddRectFilled(min, max, kSelectionFill);
		drawList->AddRect(min, max, kSelectionColor, 0.f, 2.f);
	}

	if (isHovered && tile >= 0)
		ImGui::SetTooltip("Tile %d", tile);
}

void TileSetPanel::EditCollision(leth::TileSet &tileSet, ImVec2 origin, bool isHovered)
{
	const ImVec2 mouse = ImGui::GetMousePos();
	const ImVec2 position((mouse.x - origin.x) / m_Zoom, (mouse.y - origin.y) / m_Zoom);
	const int hovered = isHovered ? GetTileAt(tileSet, position) : -1;

	if (hovered >= 0 && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
	{
		tileSet.SetSolid(static_cast<std::uint32_t>(hovered), false);
		m_Document.MarkChanged();
	}

	if (hovered >= 0 && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
	{
		m_CollisionTile = hovered;
		m_CollisionStart = position;
	}

	if (m_CollisionTile < 0)
		return;

	const auto index = static_cast<std::uint32_t>(m_CollisionTile);
	const Rect2D tile = tileSet.GetTileRect(index);
	const auto toLocal = [&](ImVec2 point) {
		return Vector2{std::clamp(std::round(point.x - tile.position.x), 0.f, tile.size.x),
					   std::clamp(std::round(point.y - tile.position.y), 0.f, tile.size.y)};
	};

	const Vector2 start = toLocal(m_CollisionStart);
	const Vector2 end = toLocal(position);
	const Rect2D rect{.position = {std::min(start.x, end.x), std::min(start.y, end.y)},
					  .size = {std::abs(end.x - start.x), std::abs(end.y - start.y)}};
	const ImVec2 drag = ImGui::GetMouseDragDelta(ImGuiMouseButton_Left, 0.f);
	const bool isBox = !rect.IsEmpty() && std::abs(drag.x) + std::abs(drag.y) >= ImGui::GetIO().MouseDragThreshold;

	if (!ImGui::IsMouseReleased(ImGuiMouseButton_Left))
	{
		if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
			m_CollisionTile = -1;
		else if (isBox)
		{
			const ImVec2 min(origin.x + (tile.position.x + rect.position.x) * m_Zoom,
							 origin.y + (tile.position.y + rect.position.y) * m_Zoom);
			ImGui::GetWindowDrawList()->AddRect(
				min, ImVec2(min.x + rect.size.x * m_Zoom, min.y + rect.size.y * m_Zoom), kSelectionColor, 0.f, 2.f);
		}
		return;
	}

	if (!isBox)
		tileSet.SetSolid(index, !tileSet.IsSolid(index));
	else
	{
		if (tileSet.IsSolid(index))
			tileSet.SetSolid(index, false);
		tileSet.colliders[index].push_back(rect);
	}

	m_CollisionTile = -1;
	m_Document.MarkChanged();
}

void TileSetPanel::SelectTiles(const leth::TileSet &tileSet, int tile)
{
	m_SelectionEnd = tile;

	const int columns = static_cast<int>(tileSet.columns);
	const int left = std::min(m_SelectionStart % columns, tile % columns);
	const int top = std::min(m_SelectionStart / columns, tile / columns);
	const int right = std::max(m_SelectionStart % columns, tile % columns);
	const int bottom = std::max(m_SelectionStart / columns, tile / columns);

	m_Brush = {.tileSet = m_Path,
			   .width = static_cast<std::uint32_t>(right - left + 1),
			   .height = static_cast<std::uint32_t>(bottom - top + 1)};
	for (int y = top; y <= bottom; ++y)
	{
		for (int x = left; x <= right; ++x)
			m_Brush.tiles.push_back({.id = static_cast<std::uint32_t>(y * columns + x + 1)});
	}
}

void TileSetPanel::ApplyFrame()
{
	leth::Scene2D *scene = m_Document.GetScene();
	const entt::entity entity = m_Document.GetSelected();
	if (entity == entt::null || scene->GetRegistry().all_of<leth::TileMap2D>(entity))
		return;

	auto &sheet = scene->GetRegistry().get_or_emplace<leth::SpriteSheet2D>(entity);
	if (sheet.path != m_Path)
	{
		if (auto *sprite = scene->GetRegistry().try_get<leth::Sprite2D>(entity))
			sprite->size = {0.f, 0.f};
	}

	sheet.path = m_Path;
	sheet.clip.clear();
	sheet.frame = static_cast<std::uint32_t>(std::min(m_SelectionStart, m_SelectionEnd));
	m_Document.MarkChanged();
	if (!scene->ResolveAssets(entity))
		m_Document.Revert();
}
