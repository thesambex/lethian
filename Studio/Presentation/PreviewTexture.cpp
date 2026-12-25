#include <Lethian/Core/Assets/TextureLoader.hpp>
#include <Lethian/Core/Filesystem/VirtualFileSystem.hpp>
#include <Lethian/Platforms/Vulkan/RHIDriver.hpp>

#include <imgui_impl_vulkan.h>

#include "PreviewTexture.hpp"

PreviewTexture::PreviewTexture(leth::VkRHIDriver &rhi, const leth::VirtualFileSystem &vfs) : m_Rhi(rhi), m_Vfs(vfs)
{
}

bool PreviewTexture::Load(const std::string &path)
{
	const std::string source = path;
	Release();
	m_Path = source;
	if (source.empty())
		return false;

	auto texture = leth::TextureLoader::Load(m_Vfs, source);
	if (!texture)
		return false;

	m_Size = ImVec2(static_cast<float>(texture->width), static_cast<float>(texture->height));
	m_ByteCount = texture->data.size();
	texture->format = leth::ToUnorm(texture->format);

	m_Texture = m_Rhi.CreateTexture(*texture);
	if (m_Texture != leth::TextureHandle::Invalid)
		m_Descriptor =
			ImGui_ImplVulkan_AddTexture(m_Rhi.GetTextureView(m_Texture), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
	return IsValid();
}

void PreviewTexture::Release()
{
	if (m_Texture != leth::TextureHandle::Invalid)
		m_Rhi.DestroyTexture(m_Texture);
	if (m_Descriptor != VK_NULL_HANDLE)
		ImGui_ImplVulkan_RemoveTexture(m_Descriptor);

	m_Path.clear();
	m_Texture = leth::TextureHandle::Invalid;
	m_Descriptor = VK_NULL_HANDLE;
	m_Size = {};
	m_ByteCount = 0;
}
