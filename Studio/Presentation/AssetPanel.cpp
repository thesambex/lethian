#include <Lethian/Core/Assets/TextureLoader.hpp>
#include <Lethian/Core/Filesystem/VirtualFileSystem.hpp>
#include <Lethian/Platforms/Vulkan/RHIDriver.hpp>
#include <Lethian/Platforms/Windows/WindowsStorage.hpp>

#include <algorithm>
#include <cmath>
#include <string_view>

#include <imgui_impl_vulkan.h>

#include "AssetPanel.hpp"

constexpr std::string_view AssetSettingsExtension = ".asset";
constexpr const char *PlatformLabels[] = {"Windows", "Android", "iOS"};
constexpr const char *CompressionLabels[] = {"None (RGBA8)", "BC1 (no alpha)", "BC3 (alpha)"};

AssetPanel::AssetPanel(leth::VkRHIDriver &rhi, const leth::VirtualFileSystem &vfs) : m_Rhi(rhi), m_Vfs(vfs)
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
	if (m_Texture != leth::TextureHandle::Invalid)
		m_Rhi.DestroyTexture(m_Texture);
	if (m_Preview != VK_NULL_HANDLE)
		ImGui_ImplVulkan_RemoveTexture(m_Preview);

	m_Texture = leth::TextureHandle::Invalid;
	m_Preview = VK_NULL_HANDLE;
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
	LoadPreview();
}

void AssetPanel::LoadPreview()
{
	auto texture = leth::TextureLoader::Load(m_Vfs, m_Selected);
	if (!texture)
		return;

	m_PreviewSize = ImVec2(static_cast<float>(texture->width), static_cast<float>(texture->height));
	m_CookedSize = texture->data.size();
	texture->format = leth::ToUnorm(texture->format);

	m_Texture = m_Rhi.CreateTexture(*texture);
	if (m_Texture != leth::TextureHandle::Invalid)
		m_Preview =
			ImGui_ImplVulkan_AddTexture(m_Rhi.GetTextureView(m_Texture), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
}

void AssetPanel::DrawList(const char *title)
{
	if (ImGui::Begin(title))
	{
		if (m_Assets.empty())
			ImGui::TextDisabled("No assets in the project.");

		for (const std::string &path : m_Assets)
		{
			if (ImGui::Selectable(path.c_str(), path == m_Selected) && path != m_Selected)
				Select(path);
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

	if (m_Preview != VK_NULL_HANDLE)
	{
		ImGui::Text("%.0f x %.0f, %.1f KB", m_PreviewSize.x, m_PreviewSize.y, static_cast<double>(m_CookedSize) / 1024.0);

		float scale = ImGui::GetContentRegionAvail().x / m_PreviewSize.x;
		if (scale > 1.f)
			scale = std::floor(scale);
		ImGui::Image(reinterpret_cast<ImTextureID>(m_Preview), ImVec2(m_PreviewSize.x * scale, m_PreviewSize.y * scale));
	}

	return isSaved;
}
