#pragma once

#include <string>
#include <vector>

#include <imgui.h>
#include <vulkan/vulkan.h>

#include <ImageAsset.hpp>
#include <Lethian/Core/RHI/Sprite.hpp>
#include <Project.hpp>

namespace leth
{
	class VirtualFileSystem;
	class VkRHIDriver;
} // namespace leth

class AssetPanel
{
public:
	AssetPanel(leth::VkRHIDriver &rhi, const leth::VirtualFileSystem &vfs);

	AssetPanel(const AssetPanel &) = delete;
	AssetPanel &operator=(const AssetPanel &) = delete;

	void Refresh(const Project *project);
	void Release();

	void DrawList(const char *title);
	[[nodiscard]] bool DrawProperties(const char *title, bool isBusy);

private:
	void Select(const std::string &path);
	void LoadPreview();
	[[nodiscard]] bool DrawImageProperties(bool isBusy);

private:
	leth::VkRHIDriver &m_Rhi;
	const leth::VirtualFileSystem &m_Vfs;

	std::filesystem::path m_DataDir;
	std::vector<std::string> m_Assets;

	std::string m_Selected;
	std::string m_Error;
	ImageAsset m_SavedAsset;
	ImageAsset m_Asset;

	leth::TextureHandle m_Texture = leth::TextureHandle::Invalid;
	VkDescriptorSet m_Preview = VK_NULL_HANDLE;
	ImVec2 m_PreviewSize{};
	std::size_t m_CookedSize = 0;
};
