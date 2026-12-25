#pragma once

#include <cstdint>
#include <span>
#include <variant>
#include <vector>

#include "../CoreApi.hpp"
#include "../Math/Vector2.hpp"
#include "../Math/Vector3.hpp"

namespace leth
{
	enum class InputDeviceType : std::uint8_t
	{
		Keyboard,
		Mouse,
		Gamepad,
		Handheld
	};

	struct InputDevice
	{
		InputDeviceType type = InputDeviceType::Keyboard;
		std::uint8_t index = 0;

		bool operator==(const InputDevice &) const = default;
	};

	enum class Key : std::uint8_t
	{
		Unknown,

		A,
		B,
		C,
		D,
		E,
		F,
		G,
		H,
		I,
		J,
		K,
		L,
		M,
		N,
		O,
		P,
		Q,
		R,
		S,
		T,
		U,
		V,
		W,
		X,
		Y,
		Z,
		Num0,
		Num1,
		Num2,
		Num3,
		Num4,
		Num5,
		Num6,
		Num7,
		Num8,
		Num9,
		F1,
		F2,
		F3,
		F4,
		F5,
		F6,
		F7,
		F8,
		F9,
		F10,
		F11,
		F12,

		Escape,
		Tab,
		CapsLock,
		Space,
		Enter,
		Backspace,

		LeftShift,
		RightShift,
		LeftControl,
		RightControl,
		LeftAlt,
		RightAlt,
		LeftSuper,
		RightSuper,
		Menu,

		Left,
		Right,
		Up,
		Down,
		Insert,
		Delete,
		Home,
		End,
		PageUp,
		PageDown,

		Grave,
		Minus,
		Equal,
		LeftBracket,
		RightBracket,
		Backslash,
		Semicolon,
		Apostrophe,
		Comma,
		Period,
		Slash,
		IntlBackslash,
		IntlRo,

		ScrollLock,
		Pause,
		NumLock,

		Keypad0,
		Keypad1,
		Keypad2,
		Keypad3,
		Keypad4,
		Keypad5,
		Keypad6,
		Keypad7,
		Keypad8,
		Keypad9,
		KeypadDecimal,
		KeypadSeparator,
		KeypadAdd,
		KeypadSubtract,
		KeypadMultiply,
		KeypadDivide,
		KeypadEnter
	};

	enum class MouseButton : std::uint8_t
	{
		Left,
		Right,
		Middle,
		Back,
		Forward
	};

	enum class GamepadButton : std::uint8_t
	{
		South,
		East,
		West,
		North,
		DpadUp,
		DpadDown,
		DpadLeft,
		DpadRight,
		LeftShoulder,
		RightShoulder,
		LeftStick,
		RightStick,
		Start,
		Select,
		Guide,
		Touchpad
	};

	enum class GamepadAxis : std::uint8_t
	{
		LeftX,
		LeftY,
		RightX,
		RightY,
		LeftTrigger,
		RightTrigger
	};

	enum class MotionSensor : std::uint8_t
	{
		Accelerometer,
		Gyroscope
	};

	using InputButton = std::variant<Key, MouseButton, GamepadButton>;

	struct ButtonEvent
	{
		InputButton button;
		bool isPressed = false;
		bool isRepeat = false;
	};

	struct AxisEvent
	{
		GamepadAxis axis;
		float value = 0.f;
	};

	struct MouseMoveEvent
	{
		Vector2 position;
	};

	struct MouseWheelEvent
	{
		Vector2 delta;
	};

	struct MotionEvent
	{
		MotionSensor sensor;
		Vector3 value;
	};

	struct ConnectionEvent
	{
		bool isConnected = false;
	};

	using InputEventData =
		std::variant<ButtonEvent, AxisEvent, MouseMoveEvent, MouseWheelEvent, MotionEvent, ConnectionEvent>;

	struct InputEvent
	{
		InputDevice device;
		InputEventData data;
	};

	class LETH_CORE_API InputEvents
	{
	public:
		InputEvents() = default;
		InputEvents(const InputEvents &) = delete;
		InputEvents &operator=(const InputEvents &) = delete;

		void Dispatch(InputDevice device, InputEventData data);

		void ReleaseAll(InputDevice device);

		void BeginFrame();

		[[nodiscard]] std::span<const InputEvent> GetEvents() const
		{
			return m_FrameEvents;
		}

		[[nodiscard]] bool IsDown(InputButton button, std::uint8_t deviceIndex = 0) const;
		[[nodiscard]] bool WasPressed(InputButton button, std::uint8_t deviceIndex = 0) const;
		[[nodiscard]] bool WasReleased(InputButton button, std::uint8_t deviceIndex = 0) const;

		[[nodiscard]] float GetAxis(GamepadAxis axis, std::uint8_t deviceIndex = 0) const;

		[[nodiscard]] Vector2 GetMousePosition() const
		{
			return m_MousePosition;
		}

		[[nodiscard]] Vector2 GetMouseWheel() const;

	private:
		struct HeldButton
		{
			InputDevice device;
			InputButton button;

			bool operator==(const HeldButton &) const = default;
		};

		struct AxisState
		{
			InputDevice device;
			GamepadAxis axis;
			float value;
		};

		[[nodiscard]] bool HasTransition(InputButton button, std::uint8_t deviceIndex, bool isPressed) const;

	private:
		std::vector<InputEvent> m_PendingEvents;
		std::vector<InputEvent> m_FrameEvents;

		std::vector<HeldButton> m_HeldButtons;
		std::vector<AxisState> m_Axes;
		Vector2 m_MousePosition{};
	};

	class IInputSource
	{
	public:
		virtual ~IInputSource() = default;

		virtual void Poll(InputEvents &events) = 0;
	};
} // namespace leth
