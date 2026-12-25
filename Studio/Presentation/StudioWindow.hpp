#pragma once

#include <cstdint>
#include <filesystem>

#include <imgui.h>
#include <vulkan/vulkan.h>

#include "../Deploy/CookJob.hpp"

namespace leth
{
	class Window;
	class VkRHIDriver;
} // namespace leth

class StudioWindow
{
public:
	StudioWindow(leth::Window &window, leth::VkRHIDriver &rhi, const std::filesystem::path &dataDir);
	~StudioWindow();

	StudioWindow(const StudioWindow &) = delete;
	StudioWindow &operator=(const StudioWindow &) = delete;

	[[nodiscard]] bool Initialize();
	void Present();

private:
	void DrawMenuBar();
	void DrawDockSpace();
	void DrawViewport();
	void DrawTestPanel();

	void ResizeViewport(std::uint32_t width, std::uint32_t height);

private:
	leth::Window &m_Window;
	leth::VkRHIDriver &m_Rhi;

	std::filesystem::path m_DataDir;
	CookJob m_CookJob;

	bool m_IsWin32Ready = false;
	bool m_IsVulkanReady = false;
	bool m_IsDemoVisible = false;

	int m_ClickCount = 0;
	float m_SliderValue = 0.5f;

	std::uint32_t m_ViewportWidth = 0;
	std::uint32_t m_ViewportHeight = 0;
	VkDescriptorSet m_ViewportTexture = VK_NULL_HANDLE;
};
