#pragma once

#include <Windows.h>
#include <string>

#include <Lethian/Core/Config/EngineConfig.hpp>
#include <Lethian/Core/Defines.hpp>
#include <Lethian/Core/Platform/Display.hpp>

#include "WindowsApi.hpp"

namespace leth
{
	class LETH_WINDOWS_API Window : public ADisplay
	{
	public:
		explicit Window(const WindowConfig &config);
		~Window();

		bool Initialize() override;
		bool PoolEvents() override;

		LRESULT HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

		int GetExitCode() const override
		{
			return static_cast<int>(m_Msg.wParam);
		}

#if ENV_EDITOR
		using MessageHook = std::function<bool(HWND, UINT, WPARAM, LPARAM)>;

		void SetMessageHook(MessageHook hook)
		{
			m_MessageHook = std::move(hook);
		}
#endif // ENV_EDITOR

	private:
		void HandleInput(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

	private:
		std::string m_Title;
		bool m_IsMaximized;
		bool m_IsFullscreen;

#if ENV_EDITOR
		MessageHook m_MessageHook;
#endif // ENV_EDITOR

		bool m_IsInSizeMove = false;

		HWND m_Window = nullptr;
		MSG m_Msg{};
	};
} // namespace leth
