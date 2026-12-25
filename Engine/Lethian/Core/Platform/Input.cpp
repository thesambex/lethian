#include "Input.hpp"

#include <algorithm>

namespace leth
{
	void InputEvents::Dispatch(InputDevice device, InputEventData data)
	{
		if (auto *event = std::get_if<ButtonEvent>(&data))
		{
			const HeldButton held{device, event->button};
			const auto it = std::ranges::find(m_HeldButtons, held);
			const bool isHeld = it != m_HeldButtons.end();

			if (event->isPressed)
			{
				event->isRepeat = isHeld;
				if (!isHeld)
					m_HeldButtons.push_back(held);
			}
			else
			{
				if (!isHeld)
					return;

				event->isRepeat = false;
				m_HeldButtons.erase(it);
			}
		}
		else if (const auto *axisEvent = std::get_if<AxisEvent>(&data))
		{
			const auto it = std::ranges::find_if(m_Axes, [&](const AxisState &state) {
				return state.device == device && state.axis == axisEvent->axis;
			});

			if (it != m_Axes.end())
				it->value = axisEvent->value;
			else
				m_Axes.push_back({device, axisEvent->axis, axisEvent->value});
		}
		else if (const auto *moveEvent = std::get_if<MouseMoveEvent>(&data))
		{
			m_MousePosition = moveEvent->position;
		}
		else if (const auto *connectionEvent = std::get_if<ConnectionEvent>(&data);
				 connectionEvent && !connectionEvent->isConnected)
		{
			ReleaseAll(device);
		}

		m_PendingEvents.push_back({device, data});
	}

	void InputEvents::ReleaseAll(InputDevice device)
	{
		std::erase_if(m_HeldButtons, [&](const HeldButton &held) {
			if (held.device != device)
				return false;

			m_PendingEvents.push_back({device, ButtonEvent{.button = held.button, .isPressed = false}});
			return true;
		});

		for (AxisState &state : m_Axes)
		{
			if (state.device != device || state.value == 0.f)
				continue;

			state.value = 0.f;
			m_PendingEvents.push_back({device, AxisEvent{.axis = state.axis, .value = 0.f}});
		}
	}

	void InputEvents::BeginFrame()
	{
		m_FrameEvents.clear();
		m_FrameEvents.swap(m_PendingEvents);
	}

	bool InputEvents::IsDown(InputButton button, std::uint8_t deviceIndex) const
	{
		return std::ranges::any_of(m_HeldButtons, [&](const HeldButton &held) {
			return held.device.index == deviceIndex && held.button == button;
		});
	}

	bool InputEvents::WasPressed(InputButton button, std::uint8_t deviceIndex) const
	{
		return HasTransition(button, deviceIndex, true);
	}

	bool InputEvents::WasReleased(InputButton button, std::uint8_t deviceIndex) const
	{
		return HasTransition(button, deviceIndex, false);
	}

	float InputEvents::GetAxis(GamepadAxis axis, std::uint8_t deviceIndex) const
	{
		const auto it = std::ranges::find_if(
			m_Axes, [&](const AxisState &state) { return state.device.index == deviceIndex && state.axis == axis; });

		return it != m_Axes.end() ? it->value : 0.f;
	}

	Vector2 InputEvents::GetMouseWheel() const
	{
		Vector2 total{0.f, 0.f};
		for (const InputEvent &event : m_FrameEvents)
		{
			if (const auto *wheel = std::get_if<MouseWheelEvent>(&event.data))
			{
				total.x += wheel->delta.x;
				total.y += wheel->delta.y;
			}
		}
		return total;
	}

	bool InputEvents::HasTransition(InputButton button, std::uint8_t deviceIndex, bool isPressed) const
	{
		return std::ranges::any_of(m_FrameEvents, [&](const InputEvent &event) {
			const auto *data = std::get_if<ButtonEvent>(&event.data);
			return data && event.device.index == deviceIndex && data->button == button &&
				   data->isPressed == isPressed && !data->isRepeat;
		});
	}
} // namespace leth
