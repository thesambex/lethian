#include <Lethian/Core/Assets/TextureLoader.hpp>
#include <Lethian/Core/Filesystem/VirtualFileSystem.hpp>
#include <Lethian/Platforms/Vulkan/RHIDriver.hpp>
#include <Lethian/Platforms/Windows/WindowsStorage.hpp>

#include <algorithm>
#include <cmath>

#include <imgui_impl_vulkan.h>

#include "AssetPanel.hpp"

constexpr float ImageListHeight = 160.f;
constexpr const char *PlatformLabels[] = {"Windows", "Android", "iOS"};
constexpr const char *CompressionLabels[] = {"None (RGBA8)", "BC1 (no alpha)", "BC3 (alpha)"};

AssetPanel::AssetPanel(leth::VkRHIDriver &rhi, const leth::VirtualFileSystem &vfs) : m_Rhi(rhi), m_Vfs(vfs)
{
}

void AssetPanel::Refresh(const Project *project)
{
	m_Images.clear();
	if (!project)
		return;

	if (m_DataDir != project->dataDir)
	{
		m_DataDir = project->dataDir;
		m_Selected.clear();
	}

	if (const auto source = leth::WindowsStorage().OpenDirectory(m_DataDir))
		m_Images = source->GetPaths();
	std::erase_if(m_Images, [](const std::string &path) { return !IsImagePath(path); });
	std::ranges::sort(m_Images);

	const bool isSelectionValid = std::ranges::find(m_Images, m_Selected) != m_Images.end();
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

	if (m_Selected.empty())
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

bool AssetPanel::Draw(const char *title, bool isBusy)
{
	bool isChanged = false;

	if (ImGui::Begin(title))
	{
		if (m_Images.empty())
			ImGui::TextDisabled("No images in the project.");

		if (!m_Images.empty() && ImGui::BeginChild("Images", ImVec2(0.f, ImageListHeight), ImGuiChildFlags_Borders))
		{
			for (const std::string &path : m_Images)
			{
				if (ImGui::Selectable(path.c_str(), path == m_Selected) && path != m_Selected)
					Select(path);
			}
		}
		if (!m_Images.empty())
			ImGui::EndChild();

		if (!m_Selected.empty())
			isChanged = DrawInspector(isBusy);
	}

	ImGui::End();
	return isChanged;
}

bool AssetPanel::DrawInspector(bool isBusy)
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
