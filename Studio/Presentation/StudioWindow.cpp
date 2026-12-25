#include <Lethian/Platforms/Windows/Window.hpp>
#include <Lethian/Platforms/Vulkan/RHIDriver.hpp>
#include <Lethian/Core/Engine/EngineFramework.hpp>
#include <Lethian/Core/Engine/GameInstance.hpp>
#include <Lethian/Core/Utils/Logger.hpp>

#include <utility>

#include <imgui_internal.h>
#include <imgui_impl_vulkan.h>
#include <imgui_impl_win32.h>

#include "../Project/ProjectDialog.hpp"
#include "../Project/ProjectSession.hpp"
#include "StudioWindow.hpp"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

constexpr const char *ViewportTitle = "Viewport";
constexpr const char *AssetListTitle = "Assets";
constexpr const char *PropertiesTitle = "Properties";
constexpr ImVec4 ErrorColor(1.f, 0.4f, 0.4f, 1.f);
constexpr ImVec4 PlayColor(0.4f, 0.85f, 0.4f, 1.f);
constexpr float PropertiesRatio = 0.22f;
constexpr float AssetListRatio = 0.25f;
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
						   const leth::InputEvents &input, ProjectSession &session)
	: m_Window(window), m_Rhi(rhi), m_Vfs(vfs), m_Input(input), m_Session(session), m_AssetPanel(rhi, vfs)
{
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable;
	ImGui::StyleColorsDark();
}

StudioWindow::~StudioWindow()
{
	m_Window.SetMessageHook(nullptr);
	m_Rhi.SetOverlayCallback(nullptr);

	if (m_IsVulkanReady)
	{
		vkDeviceWaitIdle(m_Rhi.GetEditorContext().device);

		m_AssetPanel.Release();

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

	m_Window.SetMessageHook([](HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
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

	DrawMenuBar();
	DrawToolbar();
	DrawDockSpace();
	DrawViewport();

	m_AssetPanel.DrawList(AssetListTitle);
	if (m_AssetPanel.DrawProperties(PropertiesTitle, m_Session.IsBusy()))
		m_Session.Cook();

	if (m_Game)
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

	const bool isPlayRequested = std::exchange(m_IsPlayRequested, false);
	if (m_Session.IsFailed() || m_IsPlaying)
		return;

	ResetGame();
	m_IsPlaying = isPlayRequested && m_Game->GetScene();
	m_IsFocusRequested = m_IsPlaying;
}

void StudioWindow::ShowProject()
{
	const Project *project = m_Session.GetProject();
	if (!project)
		return;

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
		if (ImGui::MenuItem("Open project...", nullptr, false, !m_Session.IsBusy()))
			m_IsOpenRequested = true;

		ImGui::EndMenu();
	}

	if (ImGui::BeginMenu("Deploy"))
	{
		if (ImGui::MenuItem("Cook assets", nullptr, false, m_Session.GetProject() && !m_Session.IsBusy()))
			m_Session.Deploy();

		ImGui::EndMenu();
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

	m_IsPlayRequested = true;
	m_Session.Cook();
}

void StudioWindow::ResetGame()
{
	m_Game.reset();
	m_Game = std::make_unique<leth::GameInstance>(m_Vfs, m_Rhi, m_GameInput, leth::GameMetaCtx::Get().meta.startScene);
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
	const ImGuiID dockSpaceId = ImGui::GetID("StudioLayout");

	if (!ImGui::DockBuilderGetNode(dockSpaceId))
	{
		ImGui::DockBuilderAddNode(dockSpaceId, ImGuiDockNodeFlags_DockSpace);
		ImGui::DockBuilderSetNodeSize(dockSpaceId, mainViewport->WorkSize);

		ImGuiID centerId = dockSpaceId;
		const ImGuiID propertiesId =
			ImGui::DockBuilderSplitNode(centerId, ImGuiDir_Right, PropertiesRatio, nullptr, &centerId);
		const ImGuiID assetListId =
			ImGui::DockBuilderSplitNode(centerId, ImGuiDir_Down, AssetListRatio, nullptr, &centerId);

		ImGui::DockBuilderDockWindow(PropertiesTitle, propertiesId);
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
	m_ViewportOrigin = ImGui::GetCursorScreenPos();

	if (isVisible)
	{
		const ImVec2 available = ImGui::GetContentRegionAvail();

		if (available.x >= 1.f && available.y >= 1.f)
		{
			ResizeViewport(static_cast<std::uint32_t>(available.x), static_cast<std::uint32_t>(available.y));

			if (m_ViewportTexture != VK_NULL_HANDLE)
				ImGui::Image(reinterpret_cast<ImTextureID>(m_ViewportTexture),
							 ImVec2(static_cast<float>(m_ViewportWidth), static_cast<float>(m_ViewportHeight)));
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
