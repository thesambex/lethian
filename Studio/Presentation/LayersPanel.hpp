#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include <Lethian/Core/Scene/2D/Scene2d.hpp>

class Inspector;
class SceneDocument;
class TileSetPanel;

class LayersPanel
{
public:
	LayersPanel(SceneDocument &document, Inspector &inspector, TileSetPanel &tileSetPanel);

	void Draw(const char *title);

	[[nodiscard]] leth::TileMap *GetTileMap() const;
	[[nodiscard]] leth::TileLayer *GetActiveLayer();

private:
	void ConvertToNative(leth::TileMap2D &component);
	void DrawLayers(leth::TileMap &map);
	void DrawActiveLayer(leth::TileMap &map, leth::TileLayer &layer);
	void DrawSize(leth::TileMap &map);
	void SelectLayer(const leth::TileMap &map, std::size_t index);

private:
	SceneDocument &m_Document;
	Inspector &m_Inspector;
	TileSetPanel &m_TileSetPanel;

	std::string m_MapPath;
	std::size_t m_ActiveLayer = 0;
	int m_Size[2] = {0, 0};
	std::uint32_t m_KnownWidth = 0;
	std::uint32_t m_KnownHeight = 0;
};
