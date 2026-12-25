#pragma once

#include <functional>
#include <utility>

#include "../CoreApi.hpp"

namespace leth
{
	class InputEvents;

	enum class NativeWindowType
	{
		Win32,
		Android
	};

	struct LETH_CORE_API NativeWindowHandle
	{
		NativeWindowType type;
		void *window = nullptr;
		void *extras = nullptr;
	};

	class ADisplay
	{
	public:
		ADisplay() = default;
		virtual ~ADisplay() = default;

		ADisplay(const ADisplay &) = delete;
		ADisplay &operator=(const ADisplay &) = delete;

		[[nodiscard]] virtual bool Initialize() = 0;
		[[nodiscard]] virtual bool PoolEvents() = 0;
		[[nodiscard]] virtual int GetExitCode() const = 0;

		[[nodiscard]] const int &GetWidth() const
		{
			return width;
		}

		[[nodiscard]] const int &GetHeight() const
		{
			return height;
		}

		[[nodiscard]] const NativeWindowHandle &GetHandle() const
		{
			return handle;
		}

		void SetFrameCallback(std::function<void()> callback)
		{
			frameCallback = std::move(callback);
		}

		void SetInputEvents(InputEvents *events)
		{
			inputEvents = events;
		}

	protected:
		std::function<void()> frameCallback;
		InputEvents *inputEvents = nullptr;

		int width = 0, height = 0;

		NativeWindowHandle handle{};
	};
} // namespace leth
