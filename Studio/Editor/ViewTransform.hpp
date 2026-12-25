#pragma once

#include <cmath>

#include <imgui.h>

#include <Lethian/Core/Math/Vector2.hpp>
#include <Lethian/Core/Scene/2D/Camera2D.hpp>

struct ViewTransform
{
	ImVec2 origin{0.f, 0.f};
	ImVec2 size{0.f, 0.f};
	leth::Camera2D camera;

	[[nodiscard]] Vector2 GetOffset() const
	{
		return {std::floor(size.x * 0.5f) - std::round(camera.position.x * camera.zoom),
				std::floor(size.y * 0.5f) - std::round(camera.position.y * camera.zoom)};
	}

	[[nodiscard]] ImVec2 ToScreen(Vector2 world) const
	{
		const Vector2 offset = GetOffset();
		return ImVec2(origin.x + offset.x + world.x * camera.zoom, origin.y + offset.y + world.y * camera.zoom);
	}

	[[nodiscard]] Vector2 ToWorld(ImVec2 screen) const
	{
		const Vector2 offset = GetOffset();
		return {(screen.x - origin.x - offset.x) / camera.zoom, (screen.y - origin.y - offset.y) / camera.zoom};
	}
};
