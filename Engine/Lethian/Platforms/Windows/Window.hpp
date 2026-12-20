#pragma once

#include <Windows.h>
#include <string>
#include <string_view>

#include <Lethian/Core/Platform/Display.hpp>

#include "WindowsApi.hpp"

namespace leth
{
	class LETH_WINDOWS_API Window : public ADisplay
	{
	public:
		explicit Window(const std::string_view &title, const int &width = 1280, const int &height = 720);
		~Window();

		bool Initialize() override;
		bool PoolEvents() override;

		int GetExitCode() const override
		{
			return static_cast<int>(m_Msg.wParam);
		}

	private:
		std::string_view m_Title;

		HWND m_Window;
		MSG m_Msg;
	};
} // namespace leth
