#pragma once

#include <Windows.h>

#include <Lethian/Core/Platform/Input.hpp>

namespace leth
{
	[[nodiscard]] Key TranslateKey(WPARAM wParam, LPARAM lParam);

	[[nodiscard]] bool IsAltGrControl(HWND hwnd, WPARAM wParam, LPARAM lParam);
} // namespace leth
