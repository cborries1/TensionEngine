#include "Platform/GLFW/GLFWWindow.h"

#include "Tension/Core/Log.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <stdexcept>

namespace Tension
{

	namespace
	{

		int s_WindowCount = 0;

		void GlfwErrorCallback(int code, const char* description)
		{
			TN_CORE_ERROR("GLFW error {}: {}", code, description != nullptr ? description : "");
		}

		Key TranslateKey(int key)
		{
			if (key >= GLFW_KEY_A && key <= GLFW_KEY_Z)
				return static_cast<Key>(static_cast<int>(Key::A) + (key - GLFW_KEY_A));
			if (key >= GLFW_KEY_0 && key <= GLFW_KEY_9)
				return static_cast<Key>(static_cast<int>(Key::Digit0) + (key - GLFW_KEY_0));
			if (key >= GLFW_KEY_F1 && key <= GLFW_KEY_F12)
				return static_cast<Key>(static_cast<int>(Key::F1) + (key - GLFW_KEY_F1));
			if (key >= GLFW_KEY_KP_0 && key <= GLFW_KEY_KP_9)
				return static_cast<Key>(static_cast<int>(Key::Keypad0) + (key - GLFW_KEY_KP_0));

			switch (key)
			{
				case GLFW_KEY_SPACE:
					return Key::Space;
				case GLFW_KEY_APOSTROPHE:
					return Key::Apostrophe;
				case GLFW_KEY_COMMA:
					return Key::Comma;
				case GLFW_KEY_MINUS:
					return Key::Minus;
				case GLFW_KEY_PERIOD:
					return Key::Period;
				case GLFW_KEY_SLASH:
					return Key::Slash;
				case GLFW_KEY_SEMICOLON:
					return Key::Semicolon;
				case GLFW_KEY_EQUAL:
					return Key::Equal;
				case GLFW_KEY_LEFT_BRACKET:
					return Key::LeftBracket;
				case GLFW_KEY_BACKSLASH:
					return Key::Backslash;
				case GLFW_KEY_RIGHT_BRACKET:
					return Key::RightBracket;
				case GLFW_KEY_GRAVE_ACCENT:
					return Key::GraveAccent;
				case GLFW_KEY_ESCAPE:
					return Key::Escape;
				case GLFW_KEY_ENTER:
					return Key::Enter;
				case GLFW_KEY_TAB:
					return Key::Tab;
				case GLFW_KEY_BACKSPACE:
					return Key::Backspace;
				case GLFW_KEY_INSERT:
					return Key::Insert;
				case GLFW_KEY_DELETE:
					return Key::Delete;
				case GLFW_KEY_RIGHT:
					return Key::Right;
				case GLFW_KEY_LEFT:
					return Key::Left;
				case GLFW_KEY_DOWN:
					return Key::Down;
				case GLFW_KEY_UP:
					return Key::Up;
				case GLFW_KEY_PAGE_UP:
					return Key::PageUp;
				case GLFW_KEY_PAGE_DOWN:
					return Key::PageDown;
				case GLFW_KEY_HOME:
					return Key::Home;
				case GLFW_KEY_END:
					return Key::End;
				case GLFW_KEY_CAPS_LOCK:
					return Key::CapsLock;
				case GLFW_KEY_KP_DECIMAL:
					return Key::KeypadDecimal;
				case GLFW_KEY_KP_DIVIDE:
					return Key::KeypadDivide;
				case GLFW_KEY_KP_MULTIPLY:
					return Key::KeypadMultiply;
				case GLFW_KEY_KP_SUBTRACT:
					return Key::KeypadSubtract;
				case GLFW_KEY_KP_ADD:
					return Key::KeypadAdd;
				case GLFW_KEY_KP_ENTER:
					return Key::KeypadEnter;
				case GLFW_KEY_LEFT_SHIFT:
					return Key::LeftShift;
				case GLFW_KEY_LEFT_CONTROL:
					return Key::LeftControl;
				case GLFW_KEY_LEFT_ALT:
					return Key::LeftAlt;
				case GLFW_KEY_LEFT_SUPER:
					return Key::LeftSuper;
				case GLFW_KEY_RIGHT_SHIFT:
					return Key::RightShift;
				case GLFW_KEY_RIGHT_CONTROL:
					return Key::RightControl;
				case GLFW_KEY_RIGHT_ALT:
					return Key::RightAlt;
				case GLFW_KEY_RIGHT_SUPER:
					return Key::RightSuper;
				default:
					return Key::Unknown;
			}
		}

		GLFWWindow* FromHandle(GLFWwindow* handle)
		{
			return static_cast<GLFWWindow*>(glfwGetWindowUserPointer(handle));
		}

	} // namespace

	GLFWWindow::GLFWWindow(const WindowSpec& spec)
	{
		if (s_WindowCount == 0)
		{
			glfwSetErrorCallback(GlfwErrorCallback);
			if (glfwInit() != GLFW_TRUE)
				throw std::runtime_error("GLFW failed to initialize");
		}

		glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
		glfwWindowHint(GLFW_MAXIMIZED, spec.Maximized ? GLFW_TRUE : GLFW_FALSE);
		glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);
		m_Handle = glfwCreateWindow(static_cast<int>(spec.Width), static_cast<int>(spec.Height), spec.Title.c_str(),
									nullptr, nullptr);
		if (m_Handle == nullptr)
		{
			if (s_WindowCount == 0)
				glfwTerminate();
			throw std::runtime_error("GLFW failed to create a window");
		}
		++s_WindowCount;

		glfwSetWindowUserPointer(m_Handle, this);
		glfwSetFramebufferSizeCallback(m_Handle, FramebufferSizeCallback);
		glfwSetMouseButtonCallback(m_Handle, MouseButtonCallback);
		glfwSetKeyCallback(m_Handle, KeyCallback);
		glfwSetCursorPosCallback(m_Handle, CursorPositionCallback);
		glfwSetScrollCallback(m_Handle, ScrollCallback);
		glfwSetWindowFocusCallback(m_Handle, FocusCallback);
		RefreshSize();

		if (spec.Fullscreen)
			SetFullscreen(true);
	}

	GLFWWindow::~GLFWWindow()
	{
		if (m_Handle != nullptr)
			glfwDestroyWindow(m_Handle);

		--s_WindowCount;
		if (s_WindowCount == 0)
			glfwTerminate();
	}

	void GLFWWindow::BeginInputFrame()
	{
		m_Input.BeginFrame();
	}

	void GLFWWindow::PollEvents()
	{
		glfwPollEvents();
	}

	void GLFWWindow::WaitEvents(double timeoutSeconds)
	{
		glfwWaitEventsTimeout(timeoutSeconds);
	}

	bool GLFWWindow::ShouldClose() const
	{
		return glfwWindowShouldClose(m_Handle) == GLFW_TRUE;
	}

	void GLFWWindow::SetShouldClose(bool close)
	{
		glfwSetWindowShouldClose(m_Handle, close ? GLFW_TRUE : GLFW_FALSE);
	}

	float GLFWWindow::GetContentScale() const
	{
		int windowWidth = 0;
		int windowHeight = 0;
		glfwGetWindowSize(m_Handle, &windowWidth, &windowHeight);
		if (windowWidth <= 0)
			return 1.0f;
		return static_cast<float>(m_Width) / static_cast<float>(windowWidth);
	}

	void GLFWWindow::SetTitle(const std::string& title)
	{
		glfwSetWindowTitle(m_Handle, title.c_str());
	}

	void GLFWWindow::SetFullscreen(bool fullscreen)
	{
		if (fullscreen == m_Fullscreen)
			return;

		if (fullscreen)
		{
			GLFWmonitor* monitor = glfwGetPrimaryMonitor();
			const GLFWvidmode* mode = monitor != nullptr ? glfwGetVideoMode(monitor) : nullptr;
			if (mode == nullptr)
				return;
			glfwGetWindowPos(m_Handle, &m_WindowedX, &m_WindowedY);
			glfwGetWindowSize(m_Handle, &m_WindowedWidth, &m_WindowedHeight);
			glfwSetWindowMonitor(m_Handle, monitor, 0, 0, mode->width, mode->height, mode->refreshRate);
		}
		else
		{
			glfwSetWindowMonitor(m_Handle, nullptr, m_WindowedX, m_WindowedY, m_WindowedWidth, m_WindowedHeight, 0);
		}
		m_Fullscreen = fullscreen;
		RefreshSize();
	}

	void GLFWWindow::SetCursorLocked(bool locked)
	{
		m_CursorLocked = locked;
		glfwSetInputMode(m_Handle, GLFW_CURSOR, locked ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
		if (locked && glfwRawMouseMotionSupported() == GLFW_TRUE)
			glfwSetInputMode(m_Handle, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
	}

	void GLFWWindow::RefreshSize()
	{
		int width = 0;
		int height = 0;
		glfwGetFramebufferSize(m_Handle, &width, &height);
		m_Width = static_cast<std::uint32_t>(width > 0 ? width : 0);
		m_Height = static_cast<std::uint32_t>(height > 0 ? height : 0);
	}

	void GLFWWindow::FramebufferSizeCallback(GLFWwindow* handle, int width, int height)
	{
		GLFWWindow* window = FromHandle(handle);
		window->m_Width = static_cast<std::uint32_t>(width > 0 ? width : 0);
		window->m_Height = static_cast<std::uint32_t>(height > 0 ? height : 0);
	}

	void GLFWWindow::MouseButtonCallback(GLFWwindow* handle, int button, int action, int mods)
	{
		(void)mods;
		GLFWWindow* window = FromHandle(handle);
		const bool down = action == GLFW_PRESS;
		if (button == GLFW_MOUSE_BUTTON_LEFT)
			window->m_Input.SetMouseButton(MouseButton::Left, down);
		else if (button == GLFW_MOUSE_BUTTON_RIGHT)
			window->m_Input.SetMouseButton(MouseButton::Right, down);
		else if (button == GLFW_MOUSE_BUTTON_MIDDLE)
			window->m_Input.SetMouseButton(MouseButton::Middle, down);
	}

	void GLFWWindow::KeyCallback(GLFWwindow* handle, int key, int scancode, int action, int mods)
	{
		(void)scancode;
		(void)mods;
		if (action == GLFW_REPEAT)
			return;
		FromHandle(handle)->m_Input.SetKey(TranslateKey(key), action == GLFW_PRESS);
	}

	void GLFWWindow::CursorPositionCallback(GLFWwindow* handle, double x, double y)
	{
		GLFWWindow* window = FromHandle(handle);
		const float scale = window->GetContentScale();
		window->m_Input.SetMousePosition(Vector2(static_cast<float>(x) * scale, static_cast<float>(y) * scale));
	}

	void GLFWWindow::ScrollCallback(GLFWwindow* handle, double xOffset, double yOffset)
	{
		(void)xOffset;
		FromHandle(handle)->m_Input.AddScroll(static_cast<float>(yOffset));
	}

	void GLFWWindow::FocusCallback(GLFWwindow* handle, int focused)
	{
		// A key released while another window has focus never reports its release here.
		if (focused == GLFW_FALSE)
			FromHandle(handle)->m_Input.ReleaseAll();
	}

	std::unique_ptr<Window> Window::Create(const WindowSpec& spec)
	{
		return std::make_unique<GLFWWindow>(spec);
	}

} // namespace Tension
