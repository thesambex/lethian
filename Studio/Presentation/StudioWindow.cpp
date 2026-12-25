#include <Lethian/Platforms/Windows/Window.hpp>
#include <Lethian/Platforms/Vulkan/RHIDriver.hpp>
#include <Lethian/Core/Engine/EngineFramework.hpp>
#include <Lethian/Core/Engine/GameInstance.hpp>
#include <Lethian/Core/Utils/Logger.hpp>

#include <algorithm>
#include <fstream>
#include <utility>

#include <imgui_internal.h>
#include <imgui_impl_vulkan.h>
#include <imgui_impl_win32.h>
#include <ImGuizmo.h>

#include <ImageAsset.hpp>
#include <Lethian/Core/Assets/TileAssets.hpp>
#include <PathUtils.hpp>

#include "../Project/ProjectDialog.hpp"
#include "../Project/ProjectSession.hpp"
#include "StudioWindow.hpp"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

constexpr const char *ViewportTitle = "Viewport";
constexpr const char *AssetListTitle = "Assets";
constexpr const char *PropertiesTitle = "Properties";
constexpr const char *HierarchyTitle = "Scene";
constexpr const char *InspectorTitle = "Inspector";
constexpr const char *LayersTitle = "Layers";
constexpr const char *TileSetTitle = "Tileset";
constexpr const char *LogTitle = "Log";
constexpr const char *UnsavedTitle = "Unsaved changes";
constexpr ImVec4 ErrorColor(1.f, 0.4f, 0.4f, 1.f);
constexpr ImVec4 PlayColor(0.4f, 0.85f, 0.4f, 1.f);
constexpr float PropertiesRatio = 0.22f;
constexpr float AssetListRatio = 0.38f;
constexpr float HierarchyRatio = 0.2f;
constexpr float LayersRatio = 0.5f;
constexpr float TileSetRatio = 0.65f;
constexpr std::uint32_t DefaultTileSize = 16;
constexpr float PlayButtonWidth = 40.f;
constexpr std::uint32_t TexturePoolSize = 64;

static int CreateVkSurface(ImGuiViewport *viewport, ImU64 instance, const void *allocator, ImU64 *surface)
{
	const VkWin32SurfaceCreateInfoKHR createInfo{.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR,
												 .hinstance = GetModuleHandle(nullptr),
												 .hwnd = static_cast<HWND>(viewport->PlatformHandleRaw)};

	return vkCreateWin32SurfaceKHR(reinterpret_cast<VkInstance>(instance), &createInfo,
								   static_cast<const VkAllocationCallbacks *>(allocator),
								   reinterpret_cast<VkSurfaceKHR *>(surface));
}

StudioWindow::StudioWindow(leth::Window &window, leth::VkRHIDriver &rhi, const leth::VirtualFileSystem &vfs,
						   const leth::InputEvents &input, ProjectSession &session,
						   std::shared_ptr<LogSink> logSink)
	: m_Window(window), m_Rhi(rhi), m_Vfs(vfs), m_Input(input), m_Session(session), m_AssetPanel(rhi, vfs),
	  m_TileSetPanel(rhi, vfs, m_Document, m_Inspector), m_LayersPanel(m_Document, m_Inspector, m_TileSetPanel),
	  m_ScenePanel(m_Document, m_Inspector, m_TileSetPanel),
	  m_ViewportEditor(m_Document, m_ScenePanel, m_LayersPanel, m_TileSetPanel), m_LogPanel(std::move(logSink))
{
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable;
	ImGui::GetIO().ConfigWindowsMoveFromTitleBarOnly = true;
	ImGui::StyleColorsDark();

	m_Inspector.SetAssetProvider([this](leth::PropertyHint hint) { return GetAssets(hint); });
}

StudioWindow::~StudioWindow()
{
	m_Window.SetMessageHook(nullptr);
	m_Rhi.SetOverlayCallback(nullptr);

	if (m_IsVulkanReady)
	{
		vkDeviceWaitIdle(m_Rhi.GetEditorContext().device);

		m_AssetPanel.Release();
		m_TileSetPanel.Release();

		if (m_ViewportTexture != VK_NULL_HANDLE)
			ImGui_ImplVulkan_RemoveTexture(m_ViewportTexture);

		ImGui_ImplVulkan_Shutdown();
	}

	if (m_IsWin32Ready)
		ImGui_ImplWin32_Shutdown();

	ImGui::DestroyContext();
}

bool StudioWindow::Initialize()
{
	m_IsWin32Ready = ImGui_ImplWin32_Init(m_Window.GetHandle().window);
	if (!m_IsWin32Ready)
	{
		LETH_LOG_CRITICAL("[Studio] Failed to initialize the ImGui Win32 backend.");
		return false;
	}

	ImGui::GetPlatformIO().Platform_CreateVkSurface = CreateVkSurface;

	const leth::VkEditorContext context = m_Rhi.GetEditorContext();

	ImGui_ImplVulkan_InitInfo initInfo{};
	initInfo.ApiVersion = VK_API_VERSION_1_3;
	initInfo.Instance = context.instance;
	initInfo.PhysicalDevice = context.physicalDevice;
	initInfo.Device = context.device;
	initInfo.QueueFamily = context.graphicsFamily;
	initInfo.Queue = context.graphicsQueue;
	initInfo.DescriptorPoolSize = TexturePoolSize;
	initInfo.MinImageCount = context.imageCount;
	initInfo.ImageCount = context.imageCount;
	initInfo.UseDynamicRendering = true;
	initInfo.PipelineInfoMain.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
	initInfo.PipelineInfoMain.PipelineRenderingCreateInfo = {.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
															 .colorAttachmentCount = 1,
															 .pColorAttachmentFormats = &context.colorFormat};

	m_IsVulkanReady = ImGui_ImplVulkan_Init(&initInfo);
	if (!m_IsVulkanReady)
	{
		LETH_LOG_CRITICAL("[Studio] Failed to initialize the ImGui Vulkan backend.");
		return false;
	}

	m_Window.SetMessageHook([this](HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
		if (msg == WM_CLOSE && !m_IsCloseConfirmed && m_Document.IsDirty())
		{
			Confirm([this, hwnd] {
				m_IsCloseConfirmed = true;
				PostMessage(hwnd, WM_CLOSE, 0, 0);
			});
			return true;
		}
		return ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam) != 0;
	});

	m_Rhi.SetOverlayCallback([](VkCommandBuffer cmds) { ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), cmds); });

	ShowProject();

	return true;
}

void StudioWindow::Present()
{
	if (!m_IsVulkanReady)
		return;

	UpdateProject();
	ForwardInput();

	if (m_Game && m_IsPlaying)
		m_Game->Update(ImGui::GetIO().DeltaTime);

	ImGui_ImplVulkan_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::NewFrame();
	ImGuizmo::BeginFrame();

	HandleShortcuts();
	DrawMenuBar();
	DrawToolbar();
	DrawDockSpace();
	DrawViewport();

	m_ScenePanel.DrawHierarchy(HierarchyTitle);
	m_LayersPanel.Draw(LayersTitle);
	m_AssetPanel.DrawList(AssetListTitle);
	m_TileSetPanel.Draw(TileSetTitle);

	if (const ImGuiWindow *tileSetWindow = ImGui::FindWindowByName(TileSetTitle))
		ImGui::SetNextWindowDockID(tileSetWindow->DockId, ImGuiCond_FirstUseEver);
	m_LogPanel.Draw(LogTitle);

	if (m_AssetPanel.DrawProperties(PropertiesTitle, m_Session.IsBusy()))
		m_Session.Cook();
	m_ScenePanel.DrawInspector(InspectorTitle);
	DrawUnsavedPopup();

	if (const auto action = m_AssetPanel.TakeAction())
		HandleAssetAction(*action);

	if (IsEditing() && !ImGui::IsAnyItemActive() && !ImGui::IsAnyMouseDown() && !ImGuizmo::IsUsing())
		m_Document.Commit();

	if (m_Game && IsEditing())
		m_Game->Draw(m_ViewportEditor.GetCamera());
	else if (m_Game)
		m_Game->Draw();

	ImGui::Render();
}

void StudioWindow::UpdateProject()
{
	if (m_IsOpenRequested)
	{
		m_IsOpenRequested = false;

		const auto path = ShowOpenProjectDialog(m_Window.GetHandle().window);
		if (path && m_Session.Open(*path))
		{
			m_Document.Close();
			m_TileSetPanel.Open({});
			m_ScenePath.clear();
			m_Game.reset();
			m_IsPlaying = false;
			ShowProject();
		}
	}

	if (!m_Session.Update())
		return;

	if (!m_Rhi.ReloadShaders())
		LETH_LOG_ERROR("[Studio] Failed to reload the project shaders.");

	m_AssetPanel.Refresh(m_Session.GetProject());
	m_TileSetPanel.Reload();

	const bool isPlayRequested = std::exchange(m_IsPlayRequested, false);
	if (m_Session.IsFailed() || m_IsPlaying)
		return;

	ResetGame();
	m_IsPlaying = isPlayRequested && m_Game->GetScene();
	m_IsFocusRequested = m_IsPlaying;
	if (m_IsPlaying)
		m_Document.Detach();
}

void StudioWindow::ShowProject()
{
	const Project *project = m_Session.GetProject();
	if (!project)
		return;

	if (m_ScenePath.empty())
		m_ScenePath = project->startScene;

	const std::u8string name(project->name.begin(), project->name.end());
	const std::wstring title = L"Lethian Studio - " + std::filesystem::path(name).wstring();
	SetWindowTextW(static_cast<HWND>(m_Window.GetHandle().window), title.c_str());

	m_AssetPanel.Refresh(project);
}

void StudioWindow::DrawMenuBar()
{
	if (!ImGui::BeginMainMenuBar())
		return;

	if (ImGui::BeginMenu("File"))
	{
		const bool isReady = m_Session.GetProject() && !m_Session.IsBusy();
		if (ImGui::MenuItem("Open project...", nullptr, false, !m_Session.IsBusy() && !m_IsPlaying))
			Confirm([this] { m_IsOpenRequested = true; });

		ImGui::Separator();
		if (ImGui::MenuItem("New scene", nullptr, false, isReady && !m_IsPlaying))
			Confirm([this] { CreateScene(); });
		if (ImGui::MenuItem("Save scene", "Ctrl+S", false, IsEditing() && m_Document.IsDirty()))
			SaveScene();
		if (ImGui::MenuItem("Reimport assets", nullptr, false, isReady && !m_IsPlaying))
			m_Session.Cook();

		ImGui::EndMenu();
	}

	if (ImGui::BeginMenu("Edit"))
	{
		if (ImGui::MenuItem("Undo", "Ctrl+Z", false, IsEditing() && m_Document.CanUndo()))
			m_Document.Undo();
		if (ImGui::MenuItem("Redo", "Ctrl+Y", false, IsEditing() && m_Document.CanRedo()))
			m_Document.Redo();

		ImGui::Separator();
		const bool isSelected = IsEditing() && m_Document.GetSelected() != entt::null;
		if (ImGui::MenuItem("Duplicate", "Ctrl+D", false, isSelected))
			m_ScenePanel.DuplicateSelected();
		if (ImGui::MenuItem("Delete", "Del", false, isSelected))
			m_ScenePanel.DeleteSelected();

		ImGui::EndMenu();
	}

	if (ImGui::BeginMenu("Deploy"))
	{
		if (ImGui::MenuItem("Cook assets", nullptr, false, m_Session.GetProject() && !m_Session.IsBusy()))
		{
			SaveScene();
			if (m_SaveError.empty())
				m_Session.Deploy();
		}

		ImGui::EndMenu();
	}

	if (!m_SaveError.empty())
	{
		ImGui::Separator();
		ImGui::TextColored(ErrorColor, "%s", m_SaveError.c_str());
	}

	if (!m_Session.GetStatus().empty())
	{
		ImGui::Separator();
		if (m_Session.IsFailed())
			ImGui::TextColored(ErrorColor, "%s", m_Session.GetStatus().c_str());
		else
			ImGui::TextUnformatted(m_Session.GetStatus().c_str());
	}

	ImGui::EndMainMenuBar();
}

void StudioWindow::ForwardInput()
{
	const bool isActive = m_IsPlaying && m_IsViewportFocused;

	if (!isActive)
	{
		m_GameInput.ReleaseAll({leth::InputDeviceType::Keyboard});
		m_GameInput.ReleaseAll({leth::InputDeviceType::Mouse});
	}

	for (const leth::InputEvent &event : m_Input.GetEvents())
	{
		leth::InputEventData data = event.data;

		if (event.device.type == leth::InputDeviceType::Keyboard && !isActive)
			continue;

		if (event.device.type == leth::InputDeviceType::Mouse)
		{
			const auto *button = std::get_if<leth::ButtonEvent>(&data);
			const bool isPress = button && button->isPressed;
			const bool isWheel = std::holds_alternative<leth::MouseWheelEvent>(data);
			if (!isActive || ((isPress || isWheel) && !m_IsViewportHovered))
				continue;

			if (auto *move = std::get_if<leth::MouseMoveEvent>(&data))
			{
				move->position.x -= m_ViewportOrigin.x;
				move->position.y -= m_ViewportOrigin.y;
			}
		}

		m_GameInput.Dispatch(event.device, data);
	}

	m_GameInput.BeginFrame();
}

void StudioWindow::TogglePlay()
{
	if (m_IsPlaying)
	{
		m_IsPlaying = false;
		ResetGame();
		return;
	}

	SaveScene();
	if (!m_SaveError.empty())
		return;

	m_IsPlayRequested = true;
	m_Session.Cook();
}

void StudioWindow::ResetGame()
{
	m_Document.Detach();
	m_Game.reset();
	m_Game = std::make_unique<leth::GameInstance>(m_Vfs, m_Rhi, m_GameInput, m_ScenePath);
	m_Document.Attach(m_Game->GetScene(), m_ScenePath, m_Session.GetProject()->dataDir);
}

bool StudioWindow::IsEditing() const
{
	return !m_IsPlaying && m_Document.GetScene();
}

void StudioWindow::HandleShortcuts()
{
	const ImGuiIO &io = ImGui::GetIO();
	if (!IsEditing() || ImGuizmo::IsUsing() || ImGui::IsAnyMouseDown())
		return;

	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S))
		SaveScene();

	if (io.WantTextInput || ImGui::IsAnyItemActive() || m_PendingAction)
		return;

	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Z))
		m_Document.Undo();
	else if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Y) ||
			 ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Z))
		m_Document.Redo();
	else if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_D))
		m_ScenePanel.DuplicateSelected();
	else if (ImGui::IsKeyPressed(ImGuiKey_Delete, false))
		m_ScenePanel.DeleteSelected();
}

void StudioWindow::HandleAssetAction(const AssetAction &action)
{
	if (action.type == AssetAction::Type::CreateTileSet)
		CreateTileSet(action.path);
	else if (action.path.ends_with(leth::TileAssets::TileSetExtension))
		m_TileSetPanel.Open(action.path);
	else if (!m_IsPlaying && !m_Session.IsBusy())
		Confirm([this, path = action.path] { OpenScene(path); });
}

void StudioWindow::OpenScene(const std::string &path)
{
	m_Document.Close();
	m_ScenePath = path;
	ResetGame();
	m_ViewportEditor.ResetCamera();
}

void StudioWindow::CreateScene()
{
	const std::string path = m_Document.MakePath("scenes/scene", ".scene");
	const std::filesystem::path file = m_Session.GetProject()->dataDir / FromUtf8(path);

	std::error_code error;
	std::filesystem::create_directories(file.parent_path(), error);
	std::ofstream output(file, std::ios::binary | std::ios::trunc);
	output << "{\n    \"entities\": []\n}\n";
	output.close();
	if (output.fail())
	{
		m_SaveError = "Failed to create " + path;
		return;
	}

	m_SaveError.clear();
	m_Document.Close();
	m_ScenePath = path;
	m_ViewportEditor.ResetCamera();
	m_Session.Cook();
}

void StudioWindow::SaveScene()
{
	m_SaveError.clear();
	if (IsEditing() && m_Document.Save(m_SaveError))
		m_AssetPanel.Refresh(m_Session.GetProject());
}

void StudioWindow::CreateTileSet(const std::string &imagePath)
{
	if (!IsEditing())
		return;

	leth::TileSet tileSet{.path = m_Document.MakePath(imagePath, leth::TileAssets::TileSetExtension),
						  .sources = {.albedo = imagePath},
						  .tileWidth = DefaultTileSize,
						  .tileHeight = DefaultTileSize};
	const auto stored = m_Document.GetScene()->StoreTileSet(std::move(tileSet));
	m_Document.GetScene()->RefreshTileSet(*stored);
	m_Document.MarkChanged();
	m_TileSetPanel.Open(stored->path);
	ImGui::SetWindowFocus(TileSetTitle);
}

void StudioWindow::Confirm(std::function<void()> action)
{
	if (!m_Document.IsDirty())
	{
		action();
		return;
	}

	m_PendingAction = std::move(action);
	m_IsUnsavedPopupRequested = true;
}

void StudioWindow::DrawUnsavedPopup()
{
	if (std::exchange(m_IsUnsavedPopupRequested, false))
		ImGui::OpenPopup(UnsavedTitle);

	const ImVec2 center = ImGui::GetMainViewport()->GetCenter();
	ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
	if (!ImGui::BeginPopupModal(UnsavedTitle, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
		return;

	ImGui::Text("Save the changes to %s?", m_ScenePath.c_str());

	bool isConfirmed = false;
	bool isClosed = false;
	if (ImGui::Button("Save"))
	{
		SaveScene();
		isConfirmed = m_SaveError.empty();
		isClosed = true;
	}
	ImGui::SameLine();
	if (ImGui::Button("Discard"))
		isConfirmed = isClosed = true;
	ImGui::SameLine();
	if (ImGui::Button("Cancel"))
		isClosed = true;

	if (isClosed)
		ImGui::CloseCurrentPopup();
	ImGui::EndPopup();

	if (!isClosed)
		return;

	const auto action = std::exchange(m_PendingAction, nullptr);
	if (isConfirmed && action)
		action();
}

std::vector<std::string> StudioWindow::GetAssets(leth::PropertyHint hint) const
{
	const auto isMatch = [hint](std::string_view path) {
		switch (hint)
		{
		case leth::PropertyHint::Image:
			return IsImagePath(path);
		case leth::PropertyHint::TileSet:
			return path.ends_with(leth::TileAssets::TileSetExtension) || path.ends_with(".tsj");
		case leth::PropertyHint::TileMap:
			return path.ends_with(leth::TileAssets::TileMapExtension) || path.ends_with(".tmj");
		case leth::PropertyHint::Script:
			return path.ends_with(".lua");
		case leth::PropertyHint::Scene:
			return path.ends_with(".scene");
		default:
			return false;
		}
	};

	std::vector<std::string> assets;
	std::ranges::copy_if(m_AssetPanel.GetAssets(), std::back_inserter(assets), isMatch);

	if (const leth::Scene2D *scene = m_Document.GetScene())
	{
		const auto add = [&](const auto &loaded) {
			for (const auto &[path, asset] : loaded)
			{
				if (isMatch(path) && std::ranges::find(assets, path) == assets.end())
					assets.push_back(path);
			}
		};
		add(scene->GetTileSets());
		add(scene->GetTileMaps());
	}
	return assets;
}

void StudioWindow::DrawToolbar()
{
	const ImGuiStyle &style = ImGui::GetStyle();
	const float height = ImGui::GetFrameHeight() + style.WindowPadding.y * 2.f;
	constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings;

	if (ImGui::BeginViewportSideBar("##Toolbar", ImGui::GetMainViewport(), ImGuiDir_Up, height, flags))
	{
		const bool isPlaying = m_IsPlaying;

		ImGui::SetCursorPosX((ImGui::GetWindowWidth() - PlayButtonWidth) * 0.5f);
		ImGui::BeginDisabled(!isPlaying && (!m_Session.GetProject() || m_Session.IsBusy()));
		if (ImGui::Button("##Play", ImVec2(PlayButtonWidth, 0.f)))
			TogglePlay();

		const ImVec2 min = ImGui::GetItemRectMin();
		const ImVec2 max = ImGui::GetItemRectMax();
		const ImVec2 center((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f);
		const float radius = ImGui::GetFontSize() * 0.4f;
		ImDrawList *drawList = ImGui::GetWindowDrawList();

		if (isPlaying)
			drawList->AddRectFilled(ImVec2(center.x - radius, center.y - radius),
									ImVec2(center.x + radius, center.y + radius), ImGui::GetColorU32(ErrorColor));
		else
			drawList->AddTriangleFilled(ImVec2(center.x - radius, center.y - radius),
										ImVec2(center.x + radius, center.y),
										ImVec2(center.x - radius, center.y + radius), ImGui::GetColorU32(PlayColor));
		ImGui::EndDisabled();

		ImGui::SetItemTooltip(isPlaying ? "Stop" : "Play");

		if (m_Game && m_IsPlaying)
		{
			ImGui::SameLine();
			ImGui::Text("%s  %.1f s", m_Game->GetScenePath().c_str(), m_Game->GetElapsedTime());
		}

		if (m_Game && !m_Game->GetError().empty())
		{
			ImGui::SameLine();
			ImGui::TextColored(ErrorColor, "%s", m_Game->GetError().c_str());
		}
	}

	ImGui::End();
}

void StudioWindow::DrawDockSpace()
{
	const ImGuiViewport *mainViewport = ImGui::GetMainViewport();
	const ImGuiID dockSpaceId = ImGui::GetID("StudioEditorLayout");

	if (!ImGui::DockBuilderGetNode(dockSpaceId))
	{
		ImGui::DockBuilderAddNode(dockSpaceId, ImGuiDockNodeFlags_DockSpace);
		ImGui::DockBuilderSetNodeSize(dockSpaceId, mainViewport->WorkSize);

		ImGuiID centerId = dockSpaceId;
		const ImGuiID propertiesId =
			ImGui::DockBuilderSplitNode(centerId, ImGuiDir_Right, PropertiesRatio, nullptr, &centerId);
		const ImGuiID hierarchyId =
			ImGui::DockBuilderSplitNode(centerId, ImGuiDir_Left, HierarchyRatio, nullptr, &centerId);
		ImGuiID assetListId =
			ImGui::DockBuilderSplitNode(centerId, ImGuiDir_Down, AssetListRatio, nullptr, &centerId);

		ImGuiID sceneId = hierarchyId;
		const ImGuiID layersId = ImGui::DockBuilderSplitNode(sceneId, ImGuiDir_Down, LayersRatio, nullptr, &sceneId);
		const ImGuiID tileSetId =
			ImGui::DockBuilderSplitNode(assetListId, ImGuiDir_Right, TileSetRatio, nullptr, &assetListId);

		ImGui::DockBuilderDockWindow(InspectorTitle, propertiesId);
		ImGui::DockBuilderDockWindow(PropertiesTitle, propertiesId);
		ImGui::DockBuilderDockWindow(HierarchyTitle, sceneId);
		ImGui::DockBuilderDockWindow(LayersTitle, layersId);
		ImGui::DockBuilderDockWindow(TileSetTitle, tileSetId);
		ImGui::DockBuilderDockWindow(AssetListTitle, assetListId);
		ImGui::DockBuilderDockWindow(ViewportTitle, centerId);
		ImGui::DockBuilderFinish(dockSpaceId);
	}

	ImGui::DockSpaceOverViewport(dockSpaceId, mainViewport);
}

void StudioWindow::DrawViewport()
{
	if (std::exchange(m_IsFocusRequested, false))
		ImGui::SetNextWindowFocus();

	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.f, 0.f));
	const bool isVisible = ImGui::Begin(ViewportTitle, nullptr, ImGuiWindowFlags_NoScrollbar);
	ImGui::PopStyleVar();

	m_IsViewportFocused = isVisible && ImGui::IsWindowFocused();
	m_IsViewportHovered = isVisible && ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);

	if (isVisible)
		m_ViewportEditor.DrawToolbar(IsEditing());
	m_ViewportOrigin = ImGui::GetCursorScreenPos();
	m_IsViewportHovered = m_IsViewportHovered && ImGui::GetMousePos().y >= m_ViewportOrigin.y;

	if (isVisible)
	{
		const ImVec2 available = ImGui::GetContentRegionAvail();

		if (available.x >= 1.f && available.y >= 1.f)
		{
			ResizeViewport(static_cast<std::uint32_t>(available.x), static_cast<std::uint32_t>(available.y));

			if (m_ViewportTexture != VK_NULL_HANDLE)
				ImGui::Image(reinterpret_cast<ImTextureID>(m_ViewportTexture),
							 ImVec2(static_cast<float>(m_ViewportWidth), static_cast<float>(m_ViewportHeight)));

			if (m_Game && m_Game->GetScene())
				m_ViewportEditor.Draw(*m_Game->GetScene(), m_ViewportOrigin,
									  ImVec2(static_cast<float>(m_ViewportWidth), static_cast<float>(m_ViewportHeight)),
									  IsEditing(), m_IsViewportHovered);
		}
	}

	ImGui::End();
}

void StudioWindow::ResizeViewport(std::uint32_t width, std::uint32_t height)
{
	if (width == m_ViewportWidth && height == m_ViewportHeight)
		return;

	m_ViewportWidth = width;
	m_ViewportHeight = height;

	const bool isResized = m_Rhi.ResizeViewport(width, height);

	if (m_ViewportTexture != VK_NULL_HANDLE)
	{
		ImGui_ImplVulkan_RemoveTexture(m_ViewportTexture);
		m_ViewportTexture = VK_NULL_HANDLE;
	}

	if (isResized)
		m_ViewportTexture =
			ImGui_ImplVulkan_AddTexture(m_Rhi.GetViewportImageView(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
}
