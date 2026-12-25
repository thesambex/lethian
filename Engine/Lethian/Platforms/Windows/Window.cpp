#include <Lethian/Core/Utils/Logger.hpp>

#include <filesystem>

#include "WindowCallback.hpp"
#include "Window.hpp"

namespace leth
{
	const TCHAR *_className = "LethianWinClass";

	constexpr UINT_PTR SizeMoveTimerId = 1;
	constexpr UINT SizeMoveTimerIntervalMs = 16;

	Window::Window(const std::string_view &title, const int &width, const int &height) : m_Title(title)
	{
		this->width = width;
		this->height = height;
	}

	Window::~Window()
	{
		if (m_Window)
			DestroyWindow(m_Window);
	}

	bool Window::Initialize()
	{
		const HINSTANCE hInstance = GetModuleHandle(nullptr);

		WNDCLASSEX wcex;
		ZeroMemory(&wcex, sizeof(WNDCLASSEX));

		wcex.cbSize = sizeof(WNDCLASSEX);
		wcex.hInstance = hInstance;
		wcex.lpszClassName = _className;
		wcex.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
		wcex.lpfnWndProc = &WindowProc;

		if (!RegisterClassEx(&wcex))
		{
			LETH_CORE_CRITICAL("[engine] Window registration failed.");
			return false;
		}

		m_Window = CreateWindowEx(0, _className, "", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
								  width, height, nullptr, nullptr, hInstance, this);

		if (!m_Window)
		{
			LETH_CORE_CRITICAL("[engine] Failed to create window.");
			return false;
		}

		const std::u8string title(m_Title.begin(), m_Title.end());
		SetWindowTextW(m_Window, std::filesystem::path(title).c_str());

		ShowWindow(m_Window, SW_SHOWMAXIMIZED);

		RECT rect{};
		GetClientRect(m_Window, &rect);

		width = rect.right - rect.left;
		height = rect.bottom - rect.top;

		handle.type = NativeWindowType::Win32;
		handle.window = m_Window;

		return true;
	}

	LRESULT Window::HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
	{
#if ENV_EDITOR
		if (m_MessageHook && m_MessageHook(hwnd, msg, wParam, lParam))
			return TRUE;
#endif // ENV_EDITOR

		switch (msg)
		{
		case WM_SIZE:
			if (wParam != SIZE_MINIMIZED)
			{
				width = LOWORD(lParam);
				height = HIWORD(lParam);

				if (m_IsInSizeMove && frameCallback)
					frameCallback();
			}
			return 0;

		case WM_ENTERSIZEMOVE:
			m_IsInSizeMove = true;
			SetTimer(hwnd, SizeMoveTimerId, SizeMoveTimerIntervalMs, nullptr);
			return 0;

		case WM_EXITSIZEMOVE:
			m_IsInSizeMove = false;
			KillTimer(hwnd, SizeMoveTimerId);
			return 0;

		case WM_TIMER:
			if (wParam == SizeMoveTimerId)
			{
				if (m_IsInSizeMove && frameCallback)
					frameCallback();
				return 0;
			}
			break;

		case WM_DESTROY:
			PostQuitMessage(0);
			return 0;

		case WM_NCDESTROY:
			SetWindowLongPtr(hwnd, GWLP_USERDATA, 0);
			m_Window = nullptr;
			break;

		default:
			break;
		}

		return DefWindowProc(hwnd, msg, wParam, lParam);
	}

	bool Window::PoolEvents()
	{
		while (PeekMessage(&m_Msg, nullptr, 0, 0, PM_REMOVE))
		{
			if (m_Msg.message == WM_QUIT)
			{
				return false;
			}

			TranslateMessage(&m_Msg);
			DispatchMessage(&m_Msg);
		}

		return true;
	}
} // namespace leth
