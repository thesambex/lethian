#include "DebugOverlay.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace
{
	constexpr ImU32 kGridColor = IM_COL32(255, 255, 255, 40);
	constexpr ImU32 kMapColor = IM_COL32(255, 255, 255, 140);
	constexpr ImU32 kTileCollisionColor = IM_COL32(255, 80, 80, 220);
	constexpr ImU32 kTileCollisionFill = IM_COL32(255, 80, 80, 60);
	constexpr ImU32 kColliderColor = IM_COL32(80, 230, 120, 255);
	constexpr ImU32 kColliderFill = IM_COL32(80, 230, 120, 35);
	constexpr ImU32 kTriggerColor = IM_COL32(255, 210, 70, 255);
	constexpr ImU32 kTriggerFill = IM_COL32(255, 210, 70, 35);
	constexpr ImU32 kSpriteColor = IM_COL32(90, 170, 255, 220);
	constexpr ImU32 kOriginColor = IM_COL32(255, 120, 255, 255);
	constexpr ImU32 kCameraColor = IM_COL32(190, 150, 255, 220);
	constexpr ImU32 kTextColor = IM_COL32(255, 255, 255, 230);
	constexpr float kMinGridStep = 4.f;
	constexpr float kOriginSize = 5.f;
} // namespace

void DebugOverlay::DrawMenu()
{
	ImGui::Checkbox("Tile grid", &m_Layers.isGridVisible);
	ImGui::Checkbox("Tile collision", &m_Layers.isTileCollisionVisible);
	ImGui::Checkbox("Colliders and triggers", &m_Layers.isColliderVisible);
	ImGui::Checkbox("Sprite bounds", &m_Layers.isSpriteBoundsVisible);
	ImGui::Checkbox("Origins", &m_Layers.isOriginVisible);
	ImGui::Checkbox("Names", &m_Layers.isNameVisible);
	ImGui::Checkbox("Game camera", &m_Layers.isCameraVisible);
}

void DebugOverlay::Draw(leth::Scene2D &scene, const ViewTransform &view, std::uint32_t revision, bool isEditing)
{
	if (m_Revision != revision)
	{
		m_Revision = revision;
		m_Colliders.clear();
	}

	const entt::registry &registry = scene.GetRegistry();
	ImDrawList &drawList = *ImGui::GetWindowDrawList();

	for (const auto [entity, transform, tileMap] :
		 registry.view<const leth::Transform2D, const leth::TileMap2D>().each())
	{
		if (!tileMap.map)
			continue;

		const leth::Transform2D origin{.position = transform.position};
		if (m_Layers.isGridVisible)
			DrawGrid(drawList, view, origin, *tileMap.map);
		if (m_Layers.isTileCollisionVisible)
		{
			for (const Rect2D &rect : GetColliders(*tileMap.map))
				DrawBox(drawList, view, origin, rect, kTileCollisionColor, kTileCollisionFill);
		}
	}

	if (m_Layers.isSpriteBoundsVisible)
	{
		for (const auto [entity, transform, sprite] :
			 registry.view<const leth::Transform2D, const leth::Sprite2D>().each())
			DrawBox(drawList, view, transform,
					{.position = {-sprite.size.x * 0.5f, -sprite.size.y * 0.5f}, .size = sprite.size}, kSpriteColor);
	}

	if (m_Layers.isColliderVisible)
	{
		for (const auto [entity, transform, collider] :
			 registry.view<const leth::Transform2D, const leth::BoxCollider2D>().each())
			DrawBox(drawList, view, transform,
					{.position = {collider.offset.x - collider.size.x * 0.5f, collider.offset.y - collider.size.y * 0.5f},
					 .size = collider.size},
					collider.isTrigger ? kTriggerColor : kColliderColor,
					collider.isTrigger ? kTriggerFill : kColliderFill);
	}

	for (const auto [entity, transform] : registry.view<const leth::Transform2D>().each())
	{
		const ImVec2 position = view.ToScreen(transform.position);
		if (m_Layers.isOriginVisible)
		{
			drawList.AddLine(ImVec2(position.x - kOriginSize, position.y), ImVec2(position.x + kOriginSize, position.y),
							 kOriginColor);
			drawList.AddLine(ImVec2(position.x, position.y - kOriginSize), ImVec2(position.x, position.y + kOriginSize),
							 kOriginColor);
		}

		const auto *name = m_Layers.isNameVisible ? registry.try_get<leth::Name>(entity) : nullptr;
		if (name)
			drawList.AddText(ImVec2(position.x + kOriginSize, position.y + kOriginSize), kTextColor, name->value.c_str());
	}

	if (isEditing && m_Layers.isCameraVisible && scene.GetCamera().zoom > 0.f)
	{
		const leth::Camera2D &camera = scene.GetCamera();
		const Vector2 size{view.size.x / camera.zoom, view.size.y / camera.zoom};
		DrawBox(drawList, view, {.position = camera.position},
				{.position = {-size.x * 0.5f, -size.y * 0.5f}, .size = size}, kCameraColor);
	}
}

void DebugOverlay::DrawGrid(ImDrawList &drawList, const ViewTransform &view, const leth::Transform2D &transform,
							const leth::TileMap &map) const
{
	const Vector2 tile{static_cast<float>(map.tileWidth), static_cast<float>(map.tileHeight)};
	const Vector2 size{tile.x * static_cast<float>(map.width), tile.y * static_cast<float>(map.height)};
	DrawBox(drawList, view, transform, {.size = size}, kMapColor);

	if (std::min(tile.x, tile.y) * view.camera.zoom < kMinGridStep)
		return;

	const Vector2 min = view.ToWorld(view.origin);
	const Vector2 max = view.ToWorld(ImVec2(view.origin.x + view.size.x, view.origin.y + view.size.y));
	const auto getRange = [](float from, float to, float step, std::uint32_t count) {
		const float limit = static_cast<float>(count);
		return std::array{static_cast<std::uint32_t>(std::clamp(std::floor(from / step), 0.f, limit)),
						  static_cast<std::uint32_t>(std::clamp(std::ceil(to / step), 0.f, limit))};
	};
	const auto columns = getRange(min.x - transform.position.x, max.x - transform.position.x, tile.x, map.width);
	const auto rows = getRange(min.y - transform.position.y, max.y - transform.position.y, tile.y, map.height);

	const ImVec2 start = view.ToScreen(transform.position);
	const ImVec2 end = view.ToScreen({transform.position.x + size.x, transform.position.y + size.y});
	for (std::uint32_t x = columns[0]; x <= columns[1]; ++x)
	{
		const float position = start.x + static_cast<float>(x) * tile.x * view.camera.zoom;
		drawList.AddLine(ImVec2(position, start.y), ImVec2(position, end.y), kGridColor);
	}
	for (std::uint32_t y = rows[0]; y <= rows[1]; ++y)
	{
		const float position = start.y + static_cast<float>(y) * tile.y * view.camera.zoom;
		drawList.AddLine(ImVec2(start.x, position), ImVec2(end.x, position), kGridColor);
	}
}

bool DebugOverlay::GetLocalBounds(const entt::registry &registry, entt::entity entity, Rect2D &bounds)
{
	if (const auto *sprite = registry.try_get<leth::Sprite2D>(entity))
		bounds = {.position = {-sprite->size.x * 0.5f, -sprite->size.y * 0.5f}, .size = sprite->size};
	else if (const auto *collider = registry.try_get<leth::BoxCollider2D>(entity))
		bounds = {.position = {collider->offset.x - collider->size.x * 0.5f,
							   collider->offset.y - collider->size.y * 0.5f},
				  .size = collider->size};
	else if (const auto *tileMap = registry.try_get<leth::TileMap2D>(entity); tileMap && tileMap->map)
		bounds = {.size = {static_cast<float>(tileMap->map->width * tileMap->map->tileWidth),
						   static_cast<float>(tileMap->map->height * tileMap->map->tileHeight)}};
	else
		return false;
	return true;
}

void DebugOverlay::DrawBox(ImDrawList &drawList, const ViewTransform &view, const leth::Transform2D &transform,
						   const Rect2D &rect, ImU32 color, ImU32 fill, float thickness)
{
	const float sine = std::sin(transform.rotation);
	const float cosine = std::cos(transform.rotation);
	const auto place = [&](float x, float y) {
		return view.ToScreen({transform.position.x + x * cosine - y * sine, transform.position.y + x * sine + y * cosine});
	};

	const float right = rect.position.x + rect.size.x;
	const float bottom = rect.position.y + rect.size.y;
	const std::array corners = {place(rect.position.x, rect.position.y), place(right, rect.position.y),
								place(right, bottom), place(rect.position.x, bottom)};

	if (fill != 0)
		drawList.AddQuadFilled(corners[0], corners[1], corners[2], corners[3], fill);
	drawList.AddQuad(corners[0], corners[1], corners[2], corners[3], color, thickness);
}

const std::vector<Rect2D> &DebugOverlay::GetColliders(const leth::TileMap &map)
{
	const auto [entry, isNew] = m_Colliders.try_emplace(&map);
	if (isNew)
		entry->second = map.GetColliders();
	return entry->second;
}
