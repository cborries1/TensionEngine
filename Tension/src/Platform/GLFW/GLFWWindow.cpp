#include "Platform/GLFW/GLFWWindow.h"

#include "Tension/Core/Log.h"

// The window is created with GLFW_NO_API. Skip the OpenGL header GLFW includes by default.
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <cstdlib>
#include <stdexcept>
#include <thread>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#elif defined(__APPLE__)
bool PresentCocoaPixels(void* glfwWindow, const std::uint8_t* rgba, std::uint32_t width, std::uint32_t height);
#else
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#define GLFW_EXPOSE_NATIVE_X11
#include <GLFW/glfw3native.h>
#endif

namespace Tension
{

	namespace
	{

		int s_WindowCount = 0;

		void GLFWErrorCallback(int error, const char* description)
		{
			TN_CORE_ERROR("GLFW error {}: {}", error, description != nullptr ? description : "");
		}

		WindowKey MapKey(int key)
		{
			switch (key)
			{
				case GLFW_KEY_A:
					return WindowKey::A;
				case GLFW_KEY_B:
					return WindowKey::B;
				case GLFW_KEY_C:
					return WindowKey::C;
				case GLFW_KEY_D:
					return WindowKey::D;
				case GLFW_KEY_E:
					return WindowKey::E;
				case GLFW_KEY_F:
					return WindowKey::F;
				case GLFW_KEY_G:
					return WindowKey::G;
				case GLFW_KEY_H:
					return WindowKey::H;
				case GLFW_KEY_I:
					return WindowKey::I;
				case GLFW_KEY_J:
					return WindowKey::J;
				case GLFW_KEY_K:
					return WindowKey::K;
				case GLFW_KEY_L:
					return WindowKey::L;
				case GLFW_KEY_M:
					return WindowKey::M;
				case GLFW_KEY_N:
					return WindowKey::N;
				case GLFW_KEY_O:
					return WindowKey::O;
				case GLFW_KEY_P:
					return WindowKey::P;
				case GLFW_KEY_Q:
					return WindowKey::Q;
				case GLFW_KEY_R:
					return WindowKey::R;
				case GLFW_KEY_S:
					return WindowKey::S;
				case GLFW_KEY_T:
					return WindowKey::T;
				case GLFW_KEY_U:
					return WindowKey::U;
				case GLFW_KEY_V:
					return WindowKey::V;
				case GLFW_KEY_W:
					return WindowKey::W;
				case GLFW_KEY_X:
					return WindowKey::X;
				case GLFW_KEY_Y:
					return WindowKey::Y;
				case GLFW_KEY_Z:
					return WindowKey::Z;
				case GLFW_KEY_0:
					return WindowKey::Digit0;
				case GLFW_KEY_1:
					return WindowKey::Digit1;
				case GLFW_KEY_2:
					return WindowKey::Digit2;
				case GLFW_KEY_3:
					return WindowKey::Digit3;
				case GLFW_KEY_4:
					return WindowKey::Digit4;
				case GLFW_KEY_5:
					return WindowKey::Digit5;
				case GLFW_KEY_6:
					return WindowKey::Digit6;
				case GLFW_KEY_7:
					return WindowKey::Digit7;
				case GLFW_KEY_8:
					return WindowKey::Digit8;
				case GLFW_KEY_9:
					return WindowKey::Digit9;
				case GLFW_KEY_SPACE:
					return WindowKey::Space;
				case GLFW_KEY_APOSTROPHE:
					return WindowKey::Apostrophe;
				case GLFW_KEY_COMMA:
					return WindowKey::Comma;
				case GLFW_KEY_MINUS:
					return WindowKey::Minus;
				case GLFW_KEY_PERIOD:
					return WindowKey::Period;
				case GLFW_KEY_SLASH:
					return WindowKey::Slash;
				case GLFW_KEY_SEMICOLON:
					return WindowKey::Semicolon;
				case GLFW_KEY_EQUAL:
					return WindowKey::Equal;
				case GLFW_KEY_LEFT_BRACKET:
					return WindowKey::LeftBracket;
				case GLFW_KEY_BACKSLASH:
					return WindowKey::Backslash;
				case GLFW_KEY_RIGHT_BRACKET:
					return WindowKey::RightBracket;
				case GLFW_KEY_GRAVE_ACCENT:
					return WindowKey::GraveAccent;
				case GLFW_KEY_ESCAPE:
					return WindowKey::Escape;
				case GLFW_KEY_ENTER:
					return WindowKey::Enter;
				case GLFW_KEY_TAB:
					return WindowKey::Tab;
				case GLFW_KEY_BACKSPACE:
					return WindowKey::Backspace;
				case GLFW_KEY_INSERT:
					return WindowKey::Insert;
				case GLFW_KEY_DELETE:
					return WindowKey::Delete;
				case GLFW_KEY_RIGHT:
					return WindowKey::Right;
				case GLFW_KEY_LEFT:
					return WindowKey::Left;
				case GLFW_KEY_DOWN:
					return WindowKey::Down;
				case GLFW_KEY_UP:
					return WindowKey::Up;
				case GLFW_KEY_PAGE_UP:
					return WindowKey::PageUp;
				case GLFW_KEY_PAGE_DOWN:
					return WindowKey::PageDown;
				case GLFW_KEY_HOME:
					return WindowKey::Home;
				case GLFW_KEY_END:
					return WindowKey::End;
				case GLFW_KEY_CAPS_LOCK:
					return WindowKey::CapsLock;
				case GLFW_KEY_LEFT_SHIFT:
					return WindowKey::LeftShift;
				case GLFW_KEY_LEFT_CONTROL:
					return WindowKey::LeftControl;
				case GLFW_KEY_LEFT_ALT:
					return WindowKey::LeftAlt;
				case GLFW_KEY_LEFT_SUPER:
					return WindowKey::LeftSuper;
				case GLFW_KEY_RIGHT_SHIFT:
					return WindowKey::RightShift;
				case GLFW_KEY_RIGHT_CONTROL:
					return WindowKey::RightControl;
				case GLFW_KEY_RIGHT_ALT:
					return WindowKey::RightAlt;
				case GLFW_KEY_RIGHT_SUPER:
					return WindowKey::RightSuper;
				default:
					return WindowKey::Unknown;
			}
		}

#if !defined(_WIN32) && !defined(__APPLE__)
		int ShiftFromMask(unsigned long mask)
		{
			int shift = 0;
			while (mask != 0 && (mask & 1ul) == 0)
			{
				mask >>= 1;
				++shift;
			}
			return shift;
		}

		int BitsFromMask(unsigned long mask)
		{
			int bits = 0;
			while (mask != 0)
			{
				if ((mask & 1ul) != 0)
					++bits;
				mask >>= 1;
			}
			return bits;
		}

		unsigned long PackChannel(unsigned char value, int bits, int shift)
		{
			if (bits <= 0)
				return 0;

			unsigned long scaled = value;
			if (bits < 8)
				scaled = static_cast<unsigned long>(value) >> (8 - bits);
			else if (bits > 8)
				scaled = static_cast<unsigned long>(value) << (bits - 8);
			return scaled << shift;
		}

		bool PresentX11(GLFWwindow* handle, const std::uint8_t* rgba, std::uint32_t width, std::uint32_t height)
		{
			Display* display = glfwGetX11Display();
			if (display == nullptr || handle == nullptr || rgba == nullptr || width == 0 || height == 0)
				return false;

			const ::Window drawable = glfwGetX11Window(handle);
			XWindowAttributes attributes{};
			if (XGetWindowAttributes(display, drawable, &attributes) == 0 || attributes.visual == nullptr)
				return false;

			const int destinationWidth = attributes.width > 0 ? attributes.width : static_cast<int>(width);
			const int destinationHeight = attributes.height > 0 ? attributes.height : static_cast<int>(height);
			const std::size_t byteCount =
				static_cast<std::size_t>(destinationWidth) * static_cast<std::size_t>(destinationHeight) * 4;
			auto* native = static_cast<char*>(std::malloc(byteCount));
			if (native == nullptr)
				return false;

			const int redShift = ShiftFromMask(attributes.visual->red_mask);
			const int greenShift = ShiftFromMask(attributes.visual->green_mask);
			const int blueShift = ShiftFromMask(attributes.visual->blue_mask);
			const int redBits = BitsFromMask(attributes.visual->red_mask);
			const int greenBits = BitsFromMask(attributes.visual->green_mask);
			const int blueBits = BitsFromMask(attributes.visual->blue_mask);

			for (int y = 0; y < destinationHeight; ++y)
			{
				const std::uint32_t sourceY = static_cast<std::uint32_t>((static_cast<std::uint64_t>(y) * height) /
																		 static_cast<std::uint64_t>(destinationHeight));
				for (int x = 0; x < destinationWidth; ++x)
				{
					const std::uint32_t sourceX = static_cast<std::uint32_t>(
						(static_cast<std::uint64_t>(x) * width) / static_cast<std::uint64_t>(destinationWidth));
					const std::uint8_t* pixel = rgba + (static_cast<std::size_t>(sourceY) * width + sourceX) * 4;
					const unsigned long packed = PackChannel(pixel[0], redBits, redShift) |
												 PackChannel(pixel[1], greenBits, greenShift) |
												 PackChannel(pixel[2], blueBits, blueShift);
					char* destination =
						native + (static_cast<std::size_t>(y) * static_cast<std::size_t>(destinationWidth) +
								  static_cast<std::size_t>(x)) *
									 4;
					destination[0] = static_cast<char>(packed & 0xffu);
					destination[1] = static_cast<char>((packed >> 8) & 0xffu);
					destination[2] = static_cast<char>((packed >> 16) & 0xffu);
					destination[3] = static_cast<char>((packed >> 24) & 0xffu);
				}
			}

			XImage* image = XCreateImage(display, attributes.visual, static_cast<unsigned int>(attributes.depth),
										 ZPixmap, 0, native, static_cast<unsigned int>(destinationWidth),
										 static_cast<unsigned int>(destinationHeight), 32, destinationWidth * 4);
			if (image == nullptr)
			{
				std::free(native);
				return false;
			}

			image->byte_order = LSBFirst;
			GC graphicsContext = XCreateGC(display, drawable, 0, nullptr);
			XPutImage(display, drawable, graphicsContext, image, 0, 0, 0, 0,
					  static_cast<unsigned int>(destinationWidth), static_cast<unsigned int>(destinationHeight));
			XFreeGC(display, graphicsContext);
			XFlush(display);
			XDestroyImage(image);
			return true;
		}
#endif

#if defined(_WIN32)
		bool PresentWin32(GLFWwindow* handle, const std::uint8_t* rgba, std::uint32_t width, std::uint32_t height)
		{
			if (handle == nullptr || rgba == nullptr || width == 0 || height == 0)
				return false;

			HWND hwnd = glfwGetWin32Window(handle);
			HDC deviceContext = GetDC(hwnd);
			if (deviceContext == nullptr)
				return false;

			std::vector<std::uint8_t> bgra(static_cast<std::size_t>(width) * height * 4);
			for (std::size_t index = 0; index < static_cast<std::size_t>(width) * height; ++index)
			{
				bgra[index * 4 + 0] = rgba[index * 4 + 2];
				bgra[index * 4 + 1] = rgba[index * 4 + 1];
				bgra[index * 4 + 2] = rgba[index * 4 + 0];
				bgra[index * 4 + 3] = 255;
			}

			BITMAPINFO info{};
			info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
			info.bmiHeader.biWidth = static_cast<LONG>(width);
			info.bmiHeader.biHeight = -static_cast<LONG>(height);
			info.bmiHeader.biPlanes = 1;
			info.bmiHeader.biBitCount = 32;
			info.bmiHeader.biCompression = BI_RGB;
			const int copied = StretchDIBits(deviceContext, 0, 0, static_cast<int>(width), static_cast<int>(height), 0,
											 0, static_cast<int>(width), static_cast<int>(height), bgra.data(), &info,
											 DIB_RGB_COLORS, SRCCOPY);
			ReleaseDC(hwnd, deviceContext);
			return copied != 0;
		}
#endif

	} // namespace

	GLFWWindow::GLFWWindow(const WindowSpec& spec)
		: m_Width(spec.Width), m_Height(spec.Height), m_LogicalWidth(spec.Width), m_LogicalHeight(spec.Height)
	{
		if (s_WindowCount == 0)
		{
			glfwSetErrorCallback(GLFWErrorCallback);
			if (glfwInit() != GLFW_TRUE)
				throw std::runtime_error("GLFW failed to initialize");
		}

		glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
		m_Handle = glfwCreateWindow(static_cast<int>(spec.Width), static_cast<int>(spec.Height), spec.Title.c_str(),
									nullptr, nullptr);
		if (m_Handle == nullptr)
		{
			if (s_WindowCount == 0)
				glfwTerminate();
			throw std::runtime_error("GLFW failed to create a window");
		}

		glfwSetWindowUserPointer(m_Handle, this);
		glfwSetFramebufferSizeCallback(m_Handle, FramebufferSizeCallback);
		glfwSetWindowSizeCallback(m_Handle, WindowSizeCallback);
		glfwSetMouseButtonCallback(m_Handle, MouseButtonCallback);
		glfwSetKeyCallback(m_Handle, KeyCallback);
		glfwSetCharCallback(m_Handle, CharCallback);
		glfwSetScrollCallback(m_Handle, ScrollCallback);

		int framebufferWidth = 0;
		int framebufferHeight = 0;
		glfwGetFramebufferSize(m_Handle, &framebufferWidth, &framebufferHeight);
		m_Width = static_cast<std::uint32_t>(framebufferWidth > 0 ? framebufferWidth : 0);
		m_Height = static_cast<std::uint32_t>(framebufferHeight > 0 ? framebufferHeight : 0);
		int logicalWidth = 0;
		int logicalHeight = 0;
		glfwGetWindowSize(m_Handle, &logicalWidth, &logicalHeight);
		m_LogicalWidth = static_cast<std::uint32_t>(logicalWidth > 0 ? logicalWidth : 0);
		m_LogicalHeight = static_cast<std::uint32_t>(logicalHeight > 0 ? logicalHeight : 0);
		++s_WindowCount;
	}

	GLFWWindow::~GLFWWindow()
	{
		if (m_Handle != nullptr)
			glfwDestroyWindow(m_Handle);

		if (s_WindowCount > 0)
			--s_WindowCount;

		if (s_WindowCount == 0)
			glfwTerminate();
	}

	void GLFWWindow::PollEvents()
	{
		glfwPollEvents();
	}

	bool GLFWWindow::ShouldClose() const
	{
		return glfwWindowShouldClose(m_Handle) == GLFW_TRUE;
	}

	std::uint32_t GLFWWindow::GetWidth() const
	{
		return m_Width;
	}

	std::uint32_t GLFWWindow::GetHeight() const
	{
		return m_Height;
	}

	std::uint32_t GLFWWindow::GetLogicalWidth() const
	{
		return m_LogicalWidth;
	}

	std::uint32_t GLFWWindow::GetLogicalHeight() const
	{
		return m_LogicalHeight;
	}

	void* GLFWWindow::GetNativeHandle() const
	{
		return m_Handle;
	}

	void GLFWWindow::SetTitle(const std::string& title)
	{
		if (m_Handle != nullptr)
			glfwSetWindowTitle(m_Handle, title.c_str());
	}

	WindowCursor GLFWWindow::GetCursor() const
	{
		WindowCursor cursor;
		if (m_Handle == nullptr)
			return cursor;

		double x = 0.0;
		double y = 0.0;
		glfwGetCursorPos(m_Handle, &x, &y);
		cursor.X = static_cast<float>(x);
		cursor.Y = static_cast<float>(y);
		cursor.Inside = glfwGetWindowAttrib(m_Handle, GLFW_HOVERED) == GLFW_TRUE;
		return cursor;
	}

	bool GLFWWindow::IsKeyDown(WindowKey key) const
	{
		const std::size_t index = static_cast<std::size_t>(key);
		if (index >= m_KeyDown.size())
			return false;
		return m_KeyDown[index];
	}

	void GLFWWindow::ConsumeInput(std::vector<WindowInputEvent>& events)
	{
		events.swap(m_Events);
		m_Events.clear();
	}

	bool GLFWWindow::PresentPixels(const std::uint8_t* rgba, std::uint32_t width, std::uint32_t height)
	{
		bool presented = false;
		if (m_Handle != nullptr && rgba != nullptr && width > 0 && height > 0)
		{
#if defined(_WIN32)
			presented = PresentWin32(m_Handle, rgba, width, height);
#elif defined(__APPLE__)
			presented = PresentCocoaPixels(m_Handle, rgba, width, height);
#else
			presented = PresentX11(m_Handle, rgba, width, height);
#endif
		}

		PaceFrame();
		return presented;
	}

	void GLFWWindow::PaceFrame()
	{
		const auto now = std::chrono::steady_clock::now();
		if (m_PresentClockStarted && now < m_NextPresent)
			std::this_thread::sleep_until(m_NextPresent);

		m_PresentClockStarted = true;
		m_NextPresent = std::chrono::steady_clock::now() + std::chrono::milliseconds(16);
	}

	void GLFWWindow::PushKey(WindowKey key, bool down)
	{
		const std::size_t index = static_cast<std::size_t>(key);
		if (index < m_KeyDown.size())
			m_KeyDown[index] = down;

		WindowInputEvent event;
		event.Kind = WindowInputEvent::Type::Key;
		event.Key = key;
		event.Down = down;
		m_Events.push_back(event);
	}

	void GLFWWindow::FramebufferSizeCallback(GLFWwindow* handle, int width, int height)
	{
		auto* window = static_cast<GLFWWindow*>(glfwGetWindowUserPointer(handle));
		if (window == nullptr)
			return;

		window->m_Width = static_cast<std::uint32_t>(width > 0 ? width : 0);
		window->m_Height = static_cast<std::uint32_t>(height > 0 ? height : 0);
	}

	void GLFWWindow::WindowSizeCallback(GLFWwindow* handle, int width, int height)
	{
		auto* window = static_cast<GLFWWindow*>(glfwGetWindowUserPointer(handle));
		if (window == nullptr)
			return;

		window->m_LogicalWidth = static_cast<std::uint32_t>(width > 0 ? width : 0);
		window->m_LogicalHeight = static_cast<std::uint32_t>(height > 0 ? height : 0);
	}

	void GLFWWindow::MouseButtonCallback(GLFWwindow* handle, int button, int action, int mods)
	{
		(void)mods;
		auto* window = static_cast<GLFWWindow*>(glfwGetWindowUserPointer(handle));
		if (window == nullptr || (action != GLFW_PRESS && action != GLFW_RELEASE))
			return;

		WindowInputEvent event;
		event.Kind = WindowInputEvent::Type::MouseButton;
		event.Down = action == GLFW_PRESS;
		if (button == GLFW_MOUSE_BUTTON_RIGHT)
			event.Button = WindowMouseButton::Right;
		else if (button == GLFW_MOUSE_BUTTON_MIDDLE)
			event.Button = WindowMouseButton::Middle;
		else
			event.Button = WindowMouseButton::Left;
		window->m_Events.push_back(event);
	}

	void GLFWWindow::KeyCallback(GLFWwindow* handle, int key, int scancode, int action, int mods)
	{
		(void)scancode;
		(void)mods;
		auto* window = static_cast<GLFWWindow*>(glfwGetWindowUserPointer(handle));
		if (window == nullptr || action == GLFW_REPEAT)
			return;

		const WindowKey mapped = MapKey(key);
		if (mapped == WindowKey::Unknown)
			return;

		window->PushKey(mapped, action == GLFW_PRESS);
	}

	void GLFWWindow::CharCallback(GLFWwindow* handle, unsigned int codepoint)
	{
		auto* window = static_cast<GLFWWindow*>(glfwGetWindowUserPointer(handle));
		if (window == nullptr || codepoint < 32u)
			return;

		WindowInputEvent event;
		event.Kind = WindowInputEvent::Type::Text;
		event.Character = codepoint;
		window->m_Events.push_back(event);
	}

	void GLFWWindow::ScrollCallback(GLFWwindow* handle, double xOffset, double yOffset)
	{
		auto* window = static_cast<GLFWWindow*>(glfwGetWindowUserPointer(handle));
		if (window == nullptr)
			return;

		WindowInputEvent event;
		event.Kind = WindowInputEvent::Type::Scroll;
		event.ScrollX = static_cast<float>(xOffset);
		event.ScrollY = static_cast<float>(yOffset);
		window->m_Events.push_back(event);
	}

	std::unique_ptr<Window> Window::Create(const WindowSpec& spec)
	{
		return std::make_unique<GLFWWindow>(spec);
	}

} // namespace Tension
