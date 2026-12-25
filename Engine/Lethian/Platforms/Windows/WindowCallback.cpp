#include "Window.hpp"
#include "WindowCallback.hpp"

namespace leth
{
	LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
	{
		if (msg == WM_NCCREATE)
		{
			const auto *createInfo = reinterpret_cast<const CREATESTRUCT *>(lParam);
			SetWindowLongPtr(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(createInfo->lpCreateParams));
		}

		if (auto *window = reinterpret_cast<Window *>(GetWindowLongPtr(hwnd, GWLP_USERDATA)))
			return window->HandleMessage(hwnd, msg, wParam, lParam);

		return DefWindowProc(hwnd, msg, wParam, lParam);
	}
} // namespace leth
