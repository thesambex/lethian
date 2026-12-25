#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <imgui.h>
#include <vulkan/vulkan.h>

#include <Lethian/Core/Platform/Input.hpp>

#include "../Editor/Inspector.hpp"
#include "../Editor/SceneDocument.hpp"
#include "../Editor/ViewportEditor.hpp"
#include "AssetPanel.hpp"
#include "LayersPanel.hpp"
#include "LogPanel.hpp"
#include "ScenePanel.hpp"
#include "TileSetPanel.hpp"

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
				 const leth::InputEvents &input, ProjectSession &session, std::shared_ptr<LogSink> logSink);
	~StudioWindow();

	StudioWindow(const StudioWindow &) = delete;
	StudioWindow &operator=(const StudioWindow &) = delete;

	[[nodiscard]] bool Initialize();
	void Present();

private:
	void UpdateProject();
	void ShowProject();

	void ForwardInput();
	void TogglePlay();
	void ResetGame();

	void DrawMenuBar();
	void DrawToolbar();
	void DrawDockSpace();
	void DrawViewport();
	void DrawUnsavedPopup();

	void HandleShortcuts();
	void HandleAssetAction(const AssetAction &action);
	void OpenScene(const std::string &path);
	void CreateScene();
	void SaveScene();
	void CreateTileSet(const std::string &imagePath);
	void Confirm(std::function<void()> action);
	[[nodiscard]] std::vector<std::string> GetAssets(leth::PropertyHint hint) const;
	[[nodiscard]] bool IsEditing() const;

	void ResizeViewport(std::uint32_t width, std::uint32_t height);

private:
	leth::Window &m_Window;
	leth::VkRHIDriver &m_Rhi;
	const leth::VirtualFileSystem &m_Vfs;
	const leth::InputEvents &m_Input;
	leth::InputEvents m_GameInput;

	ProjectSession &m_Session;
	AssetPanel m_AssetPanel;

	SceneDocument m_Document;
	Inspector m_Inspector;
	TileSetPanel m_TileSetPanel;
	LayersPanel m_LayersPanel;
	ScenePanel m_ScenePanel;
	ViewportEditor m_ViewportEditor;
	LogPanel m_LogPanel;

	std::string m_ScenePath;
	std::string m_SaveError;
	std::function<void()> m_PendingAction;

	std::unique_ptr<leth::GameInstance> m_Game;

	bool m_IsWin32Ready = false;
	bool m_IsVulkanReady = false;
	bool m_IsOpenRequested = false;
	bool m_IsCloseConfirmed = false;
	bool m_IsUnsavedPopupRequested = false;
	bool m_IsPlayRequested = false;
	bool m_IsPlaying = false;
	bool m_IsViewportFocused = false;
	bool m_IsViewportHovered = false;
	bool m_IsFocusRequested = false;

	ImVec2 m_ViewportOrigin{0.f, 0.f};
	std::uint32_t m_ViewportWidth = 0;
	std::uint32_t m_ViewportHeight = 0;
	VkDescriptorSet m_ViewportTexture = VK_NULL_HANDLE;
};
