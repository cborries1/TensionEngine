#include "Tension/Core/Input.h"

#include <cctype>
#include <string>

namespace Tension
{

	namespace
	{

		constexpr std::string_view kKeyNames[] = {"Unknown",
												  "A",
												  "B",
												  "C",
												  "D",
												  "E",
												  "F",
												  "G",
												  "H",
												  "I",
												  "J",
												  "K",
												  "L",
												  "M",
												  "N",
												  "O",
												  "P",
												  "Q",
												  "R",
												  "S",
												  "T",
												  "U",
												  "V",
												  "W",
												  "X",
												  "Y",
												  "Z",
												  "0",
												  "1",
												  "2",
												  "3",
												  "4",
												  "5",
												  "6",
												  "7",
												  "8",
												  "9",
												  "Space",
												  "Apostrophe",
												  "Comma",
												  "Minus",
												  "Period",
												  "Slash",
												  "Semicolon",
												  "Equal",
												  "LeftBracket",
												  "Backslash",
												  "RightBracket",
												  "GraveAccent",
												  "Escape",
												  "Enter",
												  "Tab",
												  "Backspace",
												  "Insert",
												  "Delete",
												  "Right",
												  "Left",
												  "Down",
												  "Up",
												  "PageUp",
												  "PageDown",
												  "Home",
												  "End",
												  "CapsLock",
												  "F1",
												  "F2",
												  "F3",
												  "F4",
												  "F5",
												  "F6",
												  "F7",
												  "F8",
												  "F9",
												  "F10",
												  "F11",
												  "F12",
												  "Keypad0",
												  "Keypad1",
												  "Keypad2",
												  "Keypad3",
												  "Keypad4",
												  "Keypad5",
												  "Keypad6",
												  "Keypad7",
												  "Keypad8",
												  "Keypad9",
												  "KeypadDecimal",
												  "KeypadDivide",
												  "KeypadMultiply",
												  "KeypadSubtract",
												  "KeypadAdd",
												  "KeypadEnter",
												  "LeftShift",
												  "LeftControl",
												  "LeftAlt",
												  "LeftSuper",
												  "RightShift",
												  "RightControl",
												  "RightAlt",
												  "RightSuper"};

		static_assert(std::size(kKeyNames) == static_cast<std::size_t>(Key::Count), "Every key has a name");

		bool EqualsIgnoreCase(std::string_view left, std::string_view right)
		{
			if (left.size() != right.size())
				return false;
			for (std::size_t i = 0; i < left.size(); ++i)
			{
				if (std::tolower(static_cast<unsigned char>(left[i])) !=
					std::tolower(static_cast<unsigned char>(right[i])))
					return false;
			}
			return true;
		}

		std::size_t Index(Key key)
		{
			return static_cast<std::size_t>(key);
		}

		std::size_t Index(MouseButton button)
		{
			return static_cast<std::size_t>(button);
		}

	} // namespace

	void InputState::BeginFrame()
	{
		m_KeyPressed.fill(false);
		m_KeyReleased.fill(false);
		m_ButtonPressed.fill(false);
		m_ButtonReleased.fill(false);
		m_MouseDelta = Vector2(0.0f);
		m_Scroll = 0.0f;
	}

	void InputState::ReleaseAll()
	{
		for (std::size_t i = 0; i < KeyCount; ++i)
		{
			if (m_KeyDown[i])
				m_KeyReleased[i] = true;
			m_KeyDown[i] = false;
		}
		for (std::size_t i = 0; i < ButtonCount; ++i)
		{
			if (m_ButtonDown[i])
				m_ButtonReleased[i] = true;
			m_ButtonDown[i] = false;
		}
	}

	void InputState::SetKey(Key key, bool down)
	{
		const std::size_t index = Index(key);
		if (key == Key::Unknown || index >= KeyCount)
			return;
		if (down && !m_KeyDown[index])
			m_KeyPressed[index] = true;
		if (!down && m_KeyDown[index])
			m_KeyReleased[index] = true;
		m_KeyDown[index] = down;
	}

	void InputState::SetMouseButton(MouseButton button, bool down)
	{
		const std::size_t index = Index(button);
		if (index >= ButtonCount)
			return;
		if (down && !m_ButtonDown[index])
			m_ButtonPressed[index] = true;
		if (!down && m_ButtonDown[index])
			m_ButtonReleased[index] = true;
		m_ButtonDown[index] = down;
	}

	void InputState::SetMousePosition(Vector2 position)
	{
		if (m_HasMousePosition)
			m_MouseDelta += position - m_MousePosition;
		m_MousePosition = position;
		m_HasMousePosition = true;
	}

	void InputState::AddScroll(float amount)
	{
		m_Scroll += amount;
	}

	bool InputState::IsKeyDown(Key key) const
	{
		const std::size_t index = Index(key);
		return index < KeyCount && m_KeyDown[index];
	}

	bool InputState::WasKeyPressed(Key key) const
	{
		const std::size_t index = Index(key);
		return index < KeyCount && m_KeyPressed[index];
	}

	bool InputState::WasKeyReleased(Key key) const
	{
		const std::size_t index = Index(key);
		return index < KeyCount && m_KeyReleased[index];
	}

	bool InputState::IsMouseDown(MouseButton button) const
	{
		const std::size_t index = Index(button);
		return index < ButtonCount && m_ButtonDown[index];
	}

	bool InputState::WasMousePressed(MouseButton button) const
	{
		const std::size_t index = Index(button);
		return index < ButtonCount && m_ButtonPressed[index];
	}

	bool InputState::WasMouseReleased(MouseButton button) const
	{
		const std::size_t index = Index(button);
		return index < ButtonCount && m_ButtonReleased[index];
	}

	std::optional<Key> InputState::KeyFromName(std::string_view name)
	{
		for (std::size_t i = 1; i < KeyCount; ++i)
		{
			if (EqualsIgnoreCase(kKeyNames[i], name))
				return static_cast<Key>(i);
		}

		// Common aliases.
		if (EqualsIgnoreCase(name, "Return"))
			return Key::Enter;
		if (EqualsIgnoreCase(name, "Esc"))
			return Key::Escape;
		if (EqualsIgnoreCase(name, "Shift"))
			return Key::LeftShift;
		if (EqualsIgnoreCase(name, "Ctrl") || EqualsIgnoreCase(name, "Control"))
			return Key::LeftControl;
		if (EqualsIgnoreCase(name, "Alt"))
			return Key::LeftAlt;
		if (EqualsIgnoreCase(name, "LeftArrow"))
			return Key::Left;
		if (EqualsIgnoreCase(name, "RightArrow"))
			return Key::Right;
		if (EqualsIgnoreCase(name, "UpArrow"))
			return Key::Up;
		if (EqualsIgnoreCase(name, "DownArrow"))
			return Key::Down;
		return std::nullopt;
	}

	std::string_view InputState::KeyName(Key key)
	{
		const std::size_t index = Index(key);
		return index < KeyCount ? kKeyNames[index] : kKeyNames[0];
	}

	std::optional<MouseButton> InputState::MouseButtonFromName(std::string_view name)
	{
		if (EqualsIgnoreCase(name, "Left"))
			return MouseButton::Left;
		if (EqualsIgnoreCase(name, "Right"))
			return MouseButton::Right;
		if (EqualsIgnoreCase(name, "Middle"))
			return MouseButton::Middle;
		return std::nullopt;
	}

} // namespace Tension
