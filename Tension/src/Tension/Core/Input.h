#pragma once

#include "Tension/Math/Math.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace Tension
{

	enum class Key : std::uint16_t
	{
		Unknown = 0,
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
		Digit0,
		Digit1,
		Digit2,
		Digit3,
		Digit4,
		Digit5,
		Digit6,
		Digit7,
		Digit8,
		Digit9,
		Space,
		Apostrophe,
		Comma,
		Minus,
		Period,
		Slash,
		Semicolon,
		Equal,
		LeftBracket,
		Backslash,
		RightBracket,
		GraveAccent,
		Escape,
		Enter,
		Tab,
		Backspace,
		Insert,
		Delete,
		Right,
		Left,
		Down,
		Up,
		PageUp,
		PageDown,
		Home,
		End,
		CapsLock,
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
		KeypadDivide,
		KeypadMultiply,
		KeypadSubtract,
		KeypadAdd,
		KeypadEnter,
		LeftShift,
		LeftControl,
		LeftAlt,
		LeftSuper,
		RightShift,
		RightControl,
		RightAlt,
		RightSuper,
		Count
	};

	enum class MouseButton : std::uint8_t
	{
		Left = 0,
		Right,
		Middle,
		Count
	};

	// Keyboard and mouse state for one frame. Pressed and Released are edges since the previous BeginFrame.
	// Mouse position is in pixels from the top-left of the area the state describes (window or viewport).
	class InputState
	{
	public:
		static constexpr std::size_t KeyCount = static_cast<std::size_t>(Key::Count);
		static constexpr std::size_t ButtonCount = static_cast<std::size_t>(MouseButton::Count);

		// Clears edges and deltas. Held keys and buttons stay held.
		void BeginFrame();
		// Releases every key and button, recording release edges for those that were held.
		void ReleaseAll();

		void SetKey(Key key, bool down);
		void SetMouseButton(MouseButton button, bool down);
		void SetMousePosition(Vector2 position);
		void AddScroll(float amount);
		// Moves the reported mouse position so it is relative to a sub-area, such as an editor viewport.
		// The mouse delta is unchanged.
		void OffsetMouse(Vector2 offset)
		{
			m_MousePosition += offset;
		}

		bool IsKeyDown(Key key) const;
		bool WasKeyPressed(Key key) const;
		bool WasKeyReleased(Key key) const;
		bool IsMouseDown(MouseButton button) const;
		bool WasMousePressed(MouseButton button) const;
		bool WasMouseReleased(MouseButton button) const;
		Vector2 GetMousePosition() const
		{
			return m_MousePosition;
		}
		Vector2 GetMouseDelta() const
		{
			return m_MouseDelta;
		}
		float GetScroll() const
		{
			return m_Scroll;
		}

		// Names are case-insensitive: "A", "7", "Space", "Enter", "Escape", "Left", "LeftShift", "F1", ...
		static std::optional<Key> KeyFromName(std::string_view name);
		static std::string_view KeyName(Key key);
		// "Left", "Right", or "Middle", case-insensitive.
		static std::optional<MouseButton> MouseButtonFromName(std::string_view name);

	private:
		std::array<bool, KeyCount> m_KeyDown{};
		std::array<bool, KeyCount> m_KeyPressed{};
		std::array<bool, KeyCount> m_KeyReleased{};
		std::array<bool, ButtonCount> m_ButtonDown{};
		std::array<bool, ButtonCount> m_ButtonPressed{};
		std::array<bool, ButtonCount> m_ButtonReleased{};
		Vector2 m_MousePosition{0.0f};
		Vector2 m_MouseDelta{0.0f};
		float m_Scroll = 0.0f;
		bool m_HasMousePosition = false;
	};

} // namespace Tension
