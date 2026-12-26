#include <Lethian/Core/Utils/Logger.hpp>
#include <Lethian/Core/Platform/Input.hpp>

#include <filesystem>

#include <windowsx.h>

#include "Keyboard.hpp"
#include "WindowCallback.hpp"
#include "Window.hpp"

namespace leth
{
	const TCHAR *_className = "LethianWinClass";

	constexpr UINT_PTR SizeMoveTimerId = 1;
	constexpr UINT SizeMoveTimerIntervalMs = 16;

	constexpr InputDevice KeyboardDevice{InputDeviceType::Keyboard};
	constexpr InputDevice MouseDevice{InputDeviceType::Mouse};

	Window::Window(const WindowConfig &config)
		: m_Title(config.title), m_IsMaximized(config.isMaximized), m_IsFullscreen(config.isFullscreen)
	{
		width = config.width;
		height = config.height;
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

		DWORD style = WS_OVERLAPPEDWINDOW;
		int x = CW_USEDEFAULT;
		int y = CW_USEDEFAULT;

		if (m_IsFullscreen)
		{
			MONITORINFO monitor{.cbSize = sizeof(MONITORINFO)};
			if (GetMonitorInfo(MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY), &monitor))
			{
				style = WS_POPUP;
				x = monitor.rcMonitor.left;
				y = monitor.rcMonitor.top;
				width = monitor.rcMonitor.right - monitor.rcMonitor.left;
				height = monitor.rcMonitor.bottom - monitor.rcMonitor.top;
			}
			else
			{
				LETH_CORE_WARN("[engine] Failed to query the monitor, fullscreen is unavailable.");
				m_IsFullscreen = false;
			}
		}

		m_Window = CreateWindowEx(0, _className, "", style, x, y, width, height, nullptr, nullptr, hInstance, this);

		if (!m_Window)
		{
			LETH_CORE_CRITICAL("[engine] Failed to create window.");
			return false;
		}

		const std::u8string title(m_Title.begin(), m_Title.end());
		SetWindowTextW(m_Window, std::filesystem::path(title).c_str());

		ShowWindow(m_Window, m_IsMaximized && !m_IsFullscreen ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL);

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

		if (inputEvents)
			HandleInput(hwnd, msg, wParam, lParam);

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

	void Window::HandleInput(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
	{
		const auto dispatchKey = [&](Key key, bool isPressed) {
			inputEvents->Dispatch(KeyboardDevice, ButtonEvent{.button = key, .isPressed = isPressed});
		};

		const auto pressMouse = [&](MouseButton button) {
			if (GetCapture() != hwnd)
				SetCapture(hwnd);
			inputEvents->Dispatch(MouseDevice, ButtonEvent{.button = button, .isPressed = true});
		};

		const auto releaseMouse = [&](MouseButton button) {
			inputEvents->Dispatch(MouseDevice, ButtonEvent{.button = button, .isPressed = false});

			constexpr WORD anyButton = MK_LBUTTON | MK_RBUTTON | MK_MBUTTON | MK_XBUTTON1 | MK_XBUTTON2;
			if ((GET_KEYSTATE_WPARAM(wParam) & anyButton) == 0 && GetCapture() == hwnd)
				ReleaseCapture();
		};

		const auto getXButton = [&] {
			return GET_XBUTTON_WPARAM(wParam) == XBUTTON1 ? MouseButton::Back : MouseButton::Forward;
		};

		switch (msg)
		{
		case WM_KEYDOWN:
		case WM_SYSKEYDOWN:
		case WM_KEYUP:
		case WM_SYSKEYUP: {
			if (IsAltGrControl(hwnd, wParam, lParam))
				break;

			const bool isPressed = msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN;

			if (wParam == VK_SHIFT && !isPressed)
			{
				dispatchKey(Key::LeftShift, false);
				dispatchKey(Key::RightShift, false);
				break;
			}

			if (const Key key = TranslateKey(wParam, lParam); key != Key::Unknown)
				dispatchKey(key, isPressed);
			break;
		}

		case WM_LBUTTONDOWN:
			pressMouse(MouseButton::Left);
			break;
		case WM_LBUTTONUP:
			releaseMouse(MouseButton::Left);
			break;
		case WM_RBUTTONDOWN:
			pressMouse(MouseButton::Right);
			break;
		case WM_RBUTTONUP:
			releaseMouse(MouseButton::Right);
			break;
		case WM_MBUTTONDOWN:
			pressMouse(MouseButton::Middle);
			break;
		case WM_MBUTTONUP:
			releaseMouse(MouseButton::Middle);
			break;
		case WM_XBUTTONDOWN:
			pressMouse(getXButton());
			break;
		case WM_XBUTTONUP:
			releaseMouse(getXButton());
			break;

		case WM_MOUSEMOVE:
			inputEvents->Dispatch(MouseDevice, MouseMoveEvent{.position = {static_cast<float>(GET_X_LPARAM(lParam)),
																		   static_cast<float>(GET_Y_LPARAM(lParam))}});
			break;

		case WM_MOUSEWHEEL:
		case WM_MOUSEHWHEEL: {
			const float steps = static_cast<float>(GET_WHEEL_DELTA_WPARAM(wParam)) / WHEEL_DELTA;
			inputEvents->Dispatch(MouseDevice, MouseWheelEvent{.delta = msg == WM_MOUSEWHEEL ? Vector2{0.f, steps}
																							 : Vector2{steps, 0.f}});
			break;
		}

		case WM_CAPTURECHANGED:
			if (reinterpret_cast<HWND>(lParam) != hwnd)
				inputEvents->ReleaseAll(MouseDevice);
			break;

		case WM_KILLFOCUS:
			inputEvents->ReleaseAll(KeyboardDevice);
			inputEvents->ReleaseAll(MouseDevice);
			break;

		default:
			break;
		}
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
