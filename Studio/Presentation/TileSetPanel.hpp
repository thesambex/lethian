#pragma once

#include <cstdint>
#include <string>

#include "../Editor/TileBrush.hpp"
#include "PreviewTexture.hpp"

class Inspector;
class SceneDocument;

class TileSetPanel
{
public:
	TileSetPanel(leth::VkRHIDriver &rhi, const leth::VirtualFileSystem &vfs, SceneDocument &document,
				 Inspector &inspector);

	void Open(const std::string &path);
	void Reload();
	void Release();
	void Draw(const char *title);

	[[nodiscard]] const std::string &GetPath() const
	{
		return m_Path;
	}

	[[nodiscard]] TileBrush &GetBrush()
	{
		return m_Brush;
	}

private:
	enum class Mode
	{
		Select,
		Collision
	};

	void DrawHeader(bool isNative);
	void DrawSettings(leth::TileSet &tileSet, bool isNative);
	void DrawClips(leth::TileSet &tileSet);
	void DrawCanvas(leth::TileSet &tileSet, bool isNative);
	void EditCollision(leth::TileSet &tileSet, ImVec2 origin, bool isHovered);
	void SelectTiles(const leth::TileSet &tileSet, int tile);
	void ApplyFrame();

private:
	SceneDocument &m_Document;
	Inspector &m_Inspector;
	PreviewTexture m_Preview;

	std::string m_Path;
	TileBrush m_Brush;
	Mode m_Mode = Mode::Select;
	float m_Zoom = 2.f;

	int m_SelectionStart = -1;
	int m_SelectionEnd = -1;
	bool m_IsSelecting = false;

	int m_CollisionTile = -1;
	ImVec2 m_CollisionStart{};
	std::size_t m_ClipIndex = 0;
};
