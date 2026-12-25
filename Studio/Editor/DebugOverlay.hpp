#pragma once

#include <cstdint>
#include <unordered_map>
#include <vector>

#include <imgui.h>

#include <Lethian/Core/Scene/2D/Scene2d.hpp>

#include "ViewTransform.hpp"

struct DebugLayers
{
	bool isGridVisible = true;
	bool isTileCollisionVisible = true;
	bool isColliderVisible = true;
	bool isSpriteBoundsVisible = false;
	bool isOriginVisible = false;
	bool isNameVisible = false;
	bool isCameraVisible = true;
};

class DebugOverlay
{
public:
	void DrawMenu();
	void Draw(leth::Scene2D &scene, const ViewTransform &view, std::uint32_t revision, bool isEditing);

	[[nodiscard]] static bool GetLocalBounds(const entt::registry &registry, entt::entity entity, Rect2D &bounds);
	static void DrawBox(ImDrawList &drawList, const ViewTransform &view, const leth::Transform2D &transform,
						const Rect2D &rect, ImU32 color, ImU32 fill = 0, float thickness = 1.f);

private:
	void DrawGrid(ImDrawList &drawList, const ViewTransform &view, const leth::Transform2D &transform,
				  const leth::TileMap &map) const;
	[[nodiscard]] const std::vector<Rect2D> &GetColliders(const leth::TileMap &map);

private:
	DebugLayers m_Layers;
	std::uint32_t m_Revision = 0;
	std::unordered_map<const leth::TileMap *, std::vector<Rect2D>> m_Colliders;
};
