#pragma once

#include <cstdint>
#include <memory>

#include <imgui.h>
#include <vulkan/vulkan.h>

#include "AssetPanel.hpp"

namespace leth
{
	class Window;
	class VkRHIDriver;
	class VirtualFileSystem;
	class GameInstance;
} // namespace leth

class ProjectSession;

class StudioWindow
{
public:
	StudioWindow(leth::Window &window, leth::VkRHIDriver &rhi, const leth::VirtualFileSystem &vfs,
				 ProjectSession &session);
	~StudioWindow();

	StudioWindow(const StudioWindow &) = delete;
	StudioWindow &operator=(const StudioWindow &) = delete;

	[[nodiscard]] bool Initialize();
	void Present();

private:
	void UpdateProject();
	void ShowProject();

	void TogglePlay();
	void ResetGame();

	void DrawMenuBar();
	void DrawToolbar();
	void DrawDockSpace();
	void DrawViewport();

	void ResizeViewport(std::uint32_t width, std::uint32_t height);

private:
	leth::Window &m_Window;
	leth::VkRHIDriver &m_Rhi;
	const leth::VirtualFileSystem &m_Vfs;

	ProjectSession &m_Session;
	AssetPanel m_AssetPanel;
	std::unique_ptr<leth::GameInstance> m_Game;

	bool m_IsWin32Ready = false;
	bool m_IsVulkanReady = false;
	bool m_IsOpenRequested = false;
	bool m_IsPlayRequested = false;
	bool m_IsPlaying = false;

	std::uint32_t m_ViewportWidth = 0;
	std::uint32_t m_ViewportHeight = 0;
	VkDescriptorSet m_ViewportTexture = VK_NULL_HANDLE;
};
