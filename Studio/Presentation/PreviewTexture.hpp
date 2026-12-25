#pragma once

#include <cstddef>
#include <string>

#include <imgui.h>
#include <vulkan/vulkan.h>

#include <Lethian/Core/RHI/Sprite.hpp>

namespace leth
{
	class VirtualFileSystem;
	class VkRHIDriver;
} // namespace leth

class PreviewTexture
{
public:
	PreviewTexture(leth::VkRHIDriver &rhi, const leth::VirtualFileSystem &vfs);

	PreviewTexture(const PreviewTexture &) = delete;
	PreviewTexture &operator=(const PreviewTexture &) = delete;

	bool Load(const std::string &path);
	void Release();

	[[nodiscard]] bool IsValid() const
	{
		return m_Descriptor != VK_NULL_HANDLE;
	}

	[[nodiscard]] const std::string &GetPath() const
	{
		return m_Path;
	}

	[[nodiscard]] ImTextureID GetId() const
	{
		return reinterpret_cast<ImTextureID>(m_Descriptor);
	}

	[[nodiscard]] ImVec2 GetSize() const
	{
		return m_Size;
	}

	[[nodiscard]] std::size_t GetByteCount() const
	{
		return m_ByteCount;
	}

private:
	leth::VkRHIDriver &m_Rhi;
	const leth::VirtualFileSystem &m_Vfs;

	std::string m_Path;
	leth::TextureHandle m_Texture = leth::TextureHandle::Invalid;
	VkDescriptorSet m_Descriptor = VK_NULL_HANDLE;
	ImVec2 m_Size{};
	std::size_t m_ByteCount = 0;
};
