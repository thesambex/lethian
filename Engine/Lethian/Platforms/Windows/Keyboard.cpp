#include "Keyboard.hpp"

namespace
{
	constexpr UINT ExtendedPrefix = 0xE000;

	leth::Key TranslateScanCode(UINT scanCode)
	{
		using leth::Key;

		switch (scanCode)
		{
		case 0x01:
			return Key::Escape;
		case 0x02:
			return Key::Num1;
		case 0x03:
			return Key::Num2;
		case 0x04:
			return Key::Num3;
		case 0x05:
			return Key::Num4;
		case 0x06:
			return Key::Num5;
		case 0x07:
			return Key::Num6;
		case 0x08:
			return Key::Num7;
		case 0x09:
			return Key::Num8;
		case 0x0A:
			return Key::Num9;
		case 0x0B:
			return Key::Num0;
		case 0x0C:
			return Key::Minus;
		case 0x0D:
			return Key::Equal;
		case 0x0E:
			return Key::Backspace;
		case 0x0F:
			return Key::Tab;
		case 0x10:
			return Key::Q;
		case 0x11:
			return Key::W;
		case 0x12:
			return Key::E;
		case 0x13:
			return Key::R;
		case 0x14:
			return Key::T;
		case 0x15:
			return Key::Y;
		case 0x16:
			return Key::U;
		case 0x17:
			return Key::I;
		case 0x18:
			return Key::O;
		case 0x19:
			return Key::P;
		case 0x1A:
			return Key::LeftBracket;
		case 0x1B:
			return Key::RightBracket;
		case 0x1C:
			return Key::Enter;
		case 0x1D:
			return Key::LeftControl;
		case 0x1E:
			return Key::A;
		case 0x1F:
			return Key::S;
		case 0x20:
			return Key::D;
		case 0x21:
			return Key::F;
		case 0x22:
			return Key::G;
		case 0x23:
			return Key::H;
		case 0x24:
			return Key::J;
		case 0x25:
			return Key::K;
		case 0x26:
			return Key::L;
		case 0x27:
			return Key::Semicolon;
		case 0x28:
			return Key::Apostrophe;
		case 0x29:
			return Key::Grave;
		case 0x2A:
			return Key::LeftShift;
		case 0x2B:
			return Key::Backslash;
		case 0x2C:
			return Key::Z;
		case 0x2D:
			return Key::X;
		case 0x2E:
			return Key::C;
		case 0x2F:
			return Key::V;
		case 0x30:
			return Key::B;
		case 0x31:
			return Key::N;
		case 0x32:
			return Key::M;
		case 0x33:
			return Key::Comma;
		case 0x34:
			return Key::Period;
		case 0x35:
			return Key::Slash;
		case 0x36:
			return Key::RightShift;
		case 0x37:
			return Key::KeypadMultiply;
		case 0x38:
			return Key::LeftAlt;
		case 0x39:
			return Key::Space;
		case 0x3A:
			return Key::CapsLock;
		case 0x3B:
			return Key::F1;
		case 0x3C:
			return Key::F2;
		case 0x3D:
			return Key::F3;
		case 0x3E:
			return Key::F4;
		case 0x3F:
			return Key::F5;
		case 0x40:
			return Key::F6;
		case 0x41:
			return Key::F7;
		case 0x42:
			return Key::F8;
		case 0x43:
			return Key::F9;
		case 0x44:
			return Key::F10;
		case 0x45:
			return Key::Pause;
		case 0x46:
			return Key::ScrollLock;
		case 0x47:
			return Key::Keypad7;
		case 0x48:
			return Key::Keypad8;
		case 0x49:
			return Key::Keypad9;
		case 0x4A:
			return Key::KeypadSubtract;
		case 0x4B:
			return Key::Keypad4;
		case 0x4C:
			return Key::Keypad5;
		case 0x4D:
			return Key::Keypad6;
		case 0x4E:
			return Key::KeypadAdd;
		case 0x4F:
			return Key::Keypad1;
		case 0x50:
			return Key::Keypad2;
		case 0x51:
			return Key::Keypad3;
		case 0x52:
			return Key::Keypad0;
		case 0x53:
			return Key::KeypadDecimal;
		case 0x56:
			return Key::IntlBackslash;
		case 0x57:
			return Key::F11;
		case 0x58:
			return Key::F12;
		case 0x73:
			return Key::IntlRo;
		case 0x7E:
			return Key::KeypadSeparator;
		case 0xE01C:
			return Key::KeypadEnter;
		case 0xE01D:
			return Key::RightControl;
		case 0xE035:
			return Key::KeypadDivide;
		case 0xE036:
			return Key::RightShift;
		case 0xE038:
			return Key::RightAlt;
		case 0xE045:
			return Key::NumLock;
		case 0xE046:
			return Key::Pause;
		case 0xE047:
			return Key::Home;
		case 0xE048:
			return Key::Up;
		case 0xE049:
			return Key::PageUp;
		case 0xE04B:
			return Key::Left;
		case 0xE04D:
			return Key::Right;
		case 0xE04F:
			return Key::End;
		case 0xE050:
			return Key::Down;
		case 0xE051:
			return Key::PageDown;
		case 0xE052:
			return Key::Insert;
		case 0xE053:
			return Key::Delete;
		case 0xE05B:
			return Key::LeftSuper;
		case 0xE05C:
			return Key::RightSuper;
		case 0xE05D:
			return Key::Menu;
		default:
			return Key::Unknown;
		}
	}
} // namespace

namespace leth
{
	Key TranslateKey(WPARAM wParam, LPARAM lParam)
	{
		const WORD flags = HIWORD(lParam);
		UINT scanCode = LOBYTE(flags);

		bool isExtended = (flags & KF_EXTENDED) != 0;

		if (scanCode == 0)
		{
			scanCode = MapVirtualKeyW(static_cast<UINT>(wParam), MAPVK_VK_TO_VSC_EX);
			isExtended |= (wParam >= VK_PRIOR && wParam <= VK_DOWN) || wParam == VK_INSERT || wParam == VK_DELETE;
		}

		if (isExtended)
			scanCode |= ExtendedPrefix;

		return TranslateScanCode(scanCode);
	}

	bool IsAltGrControl(HWND hwnd, WPARAM wParam, LPARAM lParam)
	{
		if (wParam != VK_CONTROL || (HIWORD(lParam) & KF_EXTENDED))
			return false;

		MSG next{};
		if (!PeekMessageW(&next, hwnd, WM_KEYFIRST, WM_KEYLAST, PM_NOREMOVE))
			return false;

		const bool isKey = next.message == WM_KEYDOWN || next.message == WM_SYSKEYDOWN || next.message == WM_KEYUP ||
						   next.message == WM_SYSKEYUP;

		return isKey && next.wParam == VK_MENU && (HIWORD(next.lParam) & KF_EXTENDED) &&
			   next.time == static_cast<DWORD>(GetMessageTime());
	}
} // namespace leth
