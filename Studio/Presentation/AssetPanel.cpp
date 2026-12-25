#include <Lethian/Core/Assets/TileAssets.hpp>
#include <Lethian/Platforms/Windows/WindowsStorage.hpp>

#include <algorithm>
#include <cmath>
#include <string_view>
#include <utility>

#include <imgui.h>

#include "../Editor/Inspector.hpp"
#include "AssetPanel.hpp"

constexpr std::string_view AssetSettingsExtension = ".asset";
constexpr const char *PlatformLabels[] = {"Windows", "Android", "iOS"};
constexpr const char *CompressionLabels[] = {"None (RGBA8)", "BC1 (no alpha)", "BC3 (alpha)"};
constexpr std::string_view SceneExtension = ".scene";

static bool IsOpenable(std::string_view path)
{
	return path.ends_with(SceneExtension) || path.ends_with(leth::TileAssets::TileSetExtension);
}

AssetPanel::AssetPanel(leth::VkRHIDriver &rhi, const leth::VirtualFileSystem &vfs) : m_Preview(rhi, vfs)
{
}

void AssetPanel::Refresh(const Project *project)
{
	m_Assets.clear();
	if (!project)
		return;

	if (m_DataDir != project->dataDir)
	{
		m_DataDir = project->dataDir;
		m_Selected.clear();
	}

	if (const auto source = leth::WindowsStorage().OpenDirectory(m_DataDir))
		m_Assets = source->GetPaths();
	std::erase_if(m_Assets, [](const std::string &path) { return path.ends_with(AssetSettingsExtension); });
	std::ranges::sort(m_Assets);

	const bool isSelectionValid = std::ranges::find(m_Assets, m_Selected) != m_Assets.end();
	Select(isSelectionValid ? m_Selected : std::string());
}

void AssetPanel::Release()
{
	m_Preview.Release();
}

std::optional<AssetAction> AssetPanel::TakeAction()
{
	return std::exchange(m_Action, std::nullopt);
}

void AssetPanel::Select(const std::string &path)
{
	const std::string selected = path;

	Release();
	m_Error.clear();
	m_Selected = selected;
	m_Asset = {};
	m_SavedAsset = {};

	if (!IsImagePath(m_Selected))
		return;

	try
	{
		if (const auto source = leth::WindowsStorage().OpenDirectory(m_DataDir))
			m_SavedAsset = LoadImageAsset(*source, m_Selected);
	}
	catch (const std::exception &error)
	{
		m_Error = error.what();
	}

	m_Asset = m_SavedAsset;
	(void)m_Preview.Load(m_Selected);
}

void AssetPanel::DrawList(const char *title)
{
	if (ImGui::Begin(title))
	{
		if (m_Assets.empty())
			ImGui::TextDisabled("No assets in the project.");

		for (const std::string &path : m_Assets)
		{
			if (ImGui::Selectable(path.c_str(), path == m_Selected, ImGuiSelectableFlags_AllowDoubleClick))
			{
				if (path != m_Selected)
					Select(path);
				if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && IsOpenable(path))
					m_Action = {.type = AssetAction::Type::Open, .path = path};
			}

			if (ImGui::BeginDragDropSource())
			{
				ImGui::SetDragDropPayload(Inspector::AssetPayload, path.data(), path.size());
				ImGui::TextUnformatted(path.c_str());
				ImGui::EndDragDropSource();
			}
		}
	}

	ImGui::End();
}

bool AssetPanel::DrawProperties(const char *title, bool isBusy)
{
	bool isChanged = false;

	if (ImGui::Begin(title))
	{
		if (m_Selected.empty())
		{
			ImGui::TextDisabled("Select an asset.");
		}
		else
		{
			ImGui::TextWrapped("%s", m_Selected.c_str());

			if (IsImagePath(m_Selected))
				isChanged = DrawImageProperties(isBusy);
			else if (IsOpenable(m_Selected))
			{
				if (ImGui::Button("Open"))
					m_Action = {.type = AssetAction::Type::Open, .path = m_Selected};
			}
			else
				ImGui::TextDisabled("This asset has no properties.");
		}
	}

	ImGui::End();
	return isChanged;
}

bool AssetPanel::DrawImageProperties(bool isBusy)
{
	ImGui::SeparatorText("Compression");
	for (const TargetPlatform platform : kTargetPlatforms)
	{
		const ImageCompression current = m_Asset.GetCompression(platform);
		if (!ImGui::BeginCombo(PlatformLabels[static_cast<std::size_t>(platform)],
							   CompressionLabels[static_cast<std::size_t>(current)]))
			continue;

		for (const ImageCompression compression : GetSupportedCompressions(platform))
		{
			if (ImGui::Selectable(CompressionLabels[static_cast<std::size_t>(compression)], compression == current))
				m_Asset.SetCompression(platform, compression);
		}
		ImGui::EndCombo();
	}

	ImGui::Checkbox("sRGB", &m_Asset.isSrgb);

	bool isSaved = false;
	ImGui::BeginDisabled(isBusy || m_Asset == m_SavedAsset);
	if (ImGui::Button("Apply"))
	{
		isSaved = SaveImageAsset(m_DataDir, m_Selected, m_Asset);
		if (isSaved)
			m_SavedAsset = m_Asset;
		m_Error = isSaved ? "" : "Failed to save the image asset.";
	}
	ImGui::EndDisabled();

	if (!m_Error.empty())
		ImGui::TextWrapped("%s", m_Error.c_str());

	if (m_Preview.IsValid())
	{
		if (ImGui::Button("Create tileset / sprite sheet"))
			m_Action = {.type = AssetAction::Type::CreateTileSet, .path = m_Selected};

		const ImVec2 size = m_Preview.GetSize();
		ImGui::Text("%.0f x %.0f, %.1f KB", size.x, size.y, static_cast<double>(m_Preview.GetByteCount()) / 1024.0);

		float scale = ImGui::GetContentRegionAvail().x / size.x;
		if (scale > 1.f)
			scale = std::floor(scale);
		ImGui::Image(m_Preview.GetId(), ImVec2(size.x * scale, size.y * scale));
	}

	return isSaved;
}
