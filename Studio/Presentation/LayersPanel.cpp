#include <algorithm>
#include <memory>
#include <utility>

#include <imgui.h>

#include <Lethian/Core/Assets/TileAssets.hpp>

#include "../Editor/Inspector.hpp"
#include "../Editor/SceneDocument.hpp"
#include "LayersPanel.hpp"
#include "TileSetPanel.hpp"

namespace
{
	constexpr int kMaxMapSize = leth::TileMap::MaxSize;
}

LayersPanel::LayersPanel(SceneDocument &document, Inspector &inspector, TileSetPanel &tileSetPanel)
	: m_Document(document), m_Inspector(inspector), m_TileSetPanel(tileSetPanel)
{
}

leth::TileMap *LayersPanel::GetTileMap() const
{
	const entt::entity entity = m_Document.GetSelected();
	if (entity == entt::null)
		return nullptr;

	const auto *component = m_Document.GetScene()->GetRegistry().try_get<leth::TileMap2D>(entity);
	return component ? component->map.get() : nullptr;
}

leth::TileLayer *LayersPanel::GetActiveLayer()
{
	leth::TileMap *map = GetTileMap();
	if (!map || !SceneDocument::IsNative(map->path) || m_ActiveLayer >= map->layers.size())
		return nullptr;
	return &map->layers[m_ActiveLayer];
}

void LayersPanel::Draw(const char *title)
{
	if (!ImGui::Begin(title))
	{
		ImGui::End();
		return;
	}

	leth::TileMap *map = GetTileMap();
	if (!map)
	{
		m_MapPath.clear();
		ImGui::TextDisabled("Select an entity with a tilemap.");
		ImGui::End();
		return;
	}

	if (m_MapPath != map->path)
	{
		m_MapPath = map->path;
		SelectLayer(*map, 0);
	}

	ImGui::TextWrapped("%s", map->path.c_str());

	if (!SceneDocument::IsNative(map->path))
	{
		ImGui::TextDisabled("Tiled map (read-only), %zu layer(s)", map->layers.size());
		if (ImGui::Button("Convert to .tilemap"))
			ConvertToNative(
				m_Document.GetScene()->GetRegistry().get<leth::TileMap2D>(m_Document.GetSelected()));
		ImGui::End();
		return;
	}

	DrawLayers(*map);
	if (leth::TileLayer *layer = GetActiveLayer())
		DrawActiveLayer(*map, *layer);
	DrawSize(*map);

	ImGui::End();
}

void LayersPanel::ConvertToNative(leth::TileMap2D &component)
{
	leth::Scene2D &scene = *m_Document.GetScene();

	leth::TileMap map = *component.map;
	for (std::shared_ptr<leth::TileSet> &entry : map.tileSets)
	{
		if (SceneDocument::IsNative(entry->path))
			continue;

		leth::TileSet tileSet = *entry;
		tileSet.path = m_Document.MakePath(tileSet.path, leth::TileAssets::TileSetExtension);
		entry = scene.StoreTileSet(std::move(tileSet));
	}

	map.path = m_Document.MakePath(map.path, leth::TileAssets::TileMapExtension);
	map.solidTiles.resize(static_cast<std::size_t>(map.width) * map.height);
	component.path = map.path;

	const bool isStored = scene.StoreTileMap(std::move(map)) != nullptr;
	m_Document.MarkChanged();
	if (!isStored || !scene.ResolveAssets(m_Document.GetSelected()))
		m_Document.Revert();
}

void LayersPanel::DrawLayers(leth::TileMap &map)
{
	bool isChanged = false;

	for (std::size_t i = map.layers.size(); i-- > 0;)
	{
		leth::TileLayer &layer = map.layers[i];
		ImGui::PushID(static_cast<int>(i));
		isChanged |= ImGui::Checkbox("##Visible", &layer.isVisible);
		ImGui::SetItemTooltip("Visible");
		ImGui::SameLine();
		const std::string label = (layer.name.empty() ? "Layer " + std::to_string(i) : layer.name) + "##Layer";
		if (ImGui::Selectable(label.c_str(), i == m_ActiveLayer))
			SelectLayer(map, i);
		ImGui::PopID();
	}

	if (ImGui::Button("+"))
	{
		const std::uint32_t tileSet = m_ActiveLayer < map.layers.size() ? map.layers[m_ActiveLayer].tileSet : 0;
		map.AddLayer("Layer " + std::to_string(map.layers.size() + 1), tileSet);
		m_ActiveLayer = map.layers.size() - 1;
		isChanged = true;
	}
	ImGui::SetItemTooltip("Add layer");

	const bool hasLayer = m_ActiveLayer < map.layers.size();
	ImGui::SameLine();
	ImGui::BeginDisabled(!hasLayer);
	if (ImGui::Button("-"))
	{
		map.layers.erase(map.layers.begin() + static_cast<std::ptrdiff_t>(m_ActiveLayer));
		m_ActiveLayer = m_ActiveLayer > 0 ? m_ActiveLayer - 1 : 0;
		isChanged = true;
	}
	ImGui::SetItemTooltip("Remove layer");
	ImGui::EndDisabled();

	ImGui::SameLine();
	ImGui::BeginDisabled(m_ActiveLayer + 1 >= map.layers.size());
	if (ImGui::ArrowButton("##Up", ImGuiDir_Up))
	{
		std::swap(map.layers[m_ActiveLayer], map.layers[m_ActiveLayer + 1]);
		++m_ActiveLayer;
		isChanged = true;
	}
	ImGui::EndDisabled();

	ImGui::SameLine();
	ImGui::BeginDisabled(m_ActiveLayer == 0 || m_ActiveLayer >= map.layers.size());
	if (ImGui::ArrowButton("##Down", ImGuiDir_Down))
	{
		std::swap(map.layers[m_ActiveLayer], map.layers[m_ActiveLayer - 1]);
		--m_ActiveLayer;
		isChanged = true;
	}
	ImGui::EndDisabled();

	if (isChanged)
		m_Document.MarkChanged();
}

void LayersPanel::DrawActiveLayer(leth::TileMap &map, leth::TileLayer &layer)
{
	ImGui::SeparatorText("Active layer");
	ImGui::PushID("Active");
	bool isChanged = m_Inspector.Draw(layer);

	const leth::TileSet *current = map.GetTileSet(layer);
	std::string path = current ? current->path : std::string();
	if (m_Inspector.DrawAsset("Tileset", path, leth::PropertyHint::TileSet) && !path.empty())
	{
		auto tileSet = std::ranges::find(map.tileSets, path, [](const auto &entry) { return entry->path; });
		if (tileSet == map.tileSets.end())
		{
			if (auto loaded = m_Document.GetScene()->LoadTileSet(path))
			{
				map.tileSets.push_back(std::move(loaded));
				tileSet = map.tileSets.end() - 1;
			}
		}

		if (tileSet != map.tileSets.end())
		{
			layer.tileSet = static_cast<std::uint32_t>(tileSet - map.tileSets.begin());
			m_TileSetPanel.Open(path);
			isChanged = true;
			m_Document.MarkChanged();
			if (!m_Document.GetScene()->ResolveAssets(m_Document.GetSelected()))
			{
				m_Document.Revert();
				ImGui::PopID();
				return;
			}
		}
	}

	if (isChanged)
		m_Document.MarkChanged();
	ImGui::PopID();
}

void LayersPanel::DrawSize(leth::TileMap &map)
{
	ImGui::SeparatorText("Map");
	if (m_KnownWidth != map.width || m_KnownHeight != map.height)
	{
		m_KnownWidth = map.width;
		m_KnownHeight = map.height;
		m_Size[0] = static_cast<int>(map.width);
		m_Size[1] = static_cast<int>(map.height);
	}
	ImGui::InputInt2("Size", m_Size);
	m_Size[0] = std::clamp(m_Size[0], 1, kMaxMapSize);
	m_Size[1] = std::clamp(m_Size[1], 1, kMaxMapSize);

	const auto width = static_cast<std::uint32_t>(m_Size[0]);
	const auto height = static_cast<std::uint32_t>(m_Size[1]);
	ImGui::BeginDisabled(width == map.width && height == map.height);
	if (ImGui::Button("Resize"))
	{
		map.Resize(width, height);
		m_Document.MarkChanged();
	}
	ImGui::EndDisabled();

	int tileSize[2] = {static_cast<int>(map.tileWidth), static_cast<int>(map.tileHeight)};
	if (ImGui::DragInt2("Tile size", tileSize, 0.1f, 1, kMaxMapSize, "%d", ImGuiSliderFlags_AlwaysClamp))
	{
		map.tileWidth = static_cast<std::uint32_t>(tileSize[0]);
		map.tileHeight = static_cast<std::uint32_t>(tileSize[1]);
		m_Document.MarkChanged();
	}
}

void LayersPanel::SelectLayer(const leth::TileMap &map, std::size_t index)
{
	m_ActiveLayer = index;
	if (index >= map.layers.size())
		return;

	if (const leth::TileSet *tileSet = map.GetTileSet(map.layers[index]))
		m_TileSetPanel.Open(tileSet->path);
}
