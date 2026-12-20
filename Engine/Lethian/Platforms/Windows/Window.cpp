#include <Lethian/Core/Utils/Logger.hpp>

#include "WindowCallback.hpp"
#include "Window.hpp"

namespace leth
{
	const TCHAR *_className = "LethianWinClass";

	Window::Window(const std::string_view &title, const int &width, const int &height) : m_Title(title)
	{
		this->width = width;
		this->height = height;
	}

	Window::~Window()
	{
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

		m_Window = CreateWindowEx(0, _className, m_Title.data(), WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
								  width, height, nullptr, nullptr, hInstance, nullptr);

		if (!m_Window)
		{
			LETH_CORE_CRITICAL("[engine] Failed to create window.");
			return false;
		}

		ShowWindow(m_Window, SW_SHOWMAXIMIZED);

		RECT rect{};
		GetClientRect(m_Window, &rect);

		width = rect.right - rect.left;
		height = rect.bottom - rect.top;

		handle.type = NativeWindowType::Win32;
		handle.window = m_Window;

		return true;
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
