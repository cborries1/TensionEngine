#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace Tension
{

	struct WindowSpec
	{
		std::string Title = "Tension";
		std::uint32_t Width = 1280;
		std::uint32_t Height = 720;
	};

	enum class WindowMouseButton : std::uint8_t
	{
		Left = 0,
		Right,
		Middle
	};

	enum class WindowKey : std::uint16_t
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

	struct WindowCursor
	{
		float X = 0.0f;
		float Y = 0.0f;
		bool Inside = false;
	};

	struct WindowInputEvent
	{
		enum class Type : std::uint8_t
		{
			MouseButton,
			Key,
			Text,
			Scroll
		};

		Type Kind = Type::Key;
		WindowMouseButton Button = WindowMouseButton::Left;
		WindowKey Key = WindowKey::Unknown;
		bool Down = false;
		unsigned int Character = 0;
		float ScrollX = 0.0f;
		float ScrollY = 0.0f;
	};

	class Window
	{
	public:
		virtual ~Window() = default;

		virtual void PollEvents() = 0;
		virtual bool ShouldClose() const = 0;
		virtual std::uint32_t GetWidth() const = 0;
		virtual std::uint32_t GetHeight() const = 0;
		virtual std::uint32_t GetLogicalWidth() const = 0;
		virtual std::uint32_t GetLogicalHeight() const = 0;
		virtual void* GetNativeHandle() const = 0;
		virtual void SetTitle(const std::string& title) = 0;

		virtual WindowCursor GetCursor() const = 0;
		virtual bool IsKeyDown(WindowKey key) const = 0;
		virtual void ConsumeInput(std::vector<WindowInputEvent>& events) = 0;

		// rgba is tightly packed, top-left origin. Returns false when the window cannot show the image.
		virtual bool PresentPixels(const std::uint8_t* rgba, std::uint32_t width, std::uint32_t height) = 0;

		static std::unique_ptr<Window> Create(const WindowSpec& spec);
	};

} // namespace Tension
