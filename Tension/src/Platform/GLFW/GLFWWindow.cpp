#include "Platform/GLFW/GLFWWindow.h"

#include "Tension/Core/Log.h"

// The window is created with GLFW_NO_API. Skip the OpenGL header GLFW includes by default.
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <stdexcept>

namespace Tension
{

	namespace
	{

		int s_WindowCount = 0;

		void GLFWErrorCallback(int error, const char* description)
		{
			TN_CORE_ERROR("GLFW error {}: {}", error, description != nullptr ? description : "");
		}

	} // namespace

	GLFWWindow::GLFWWindow(const WindowSpec& spec) : m_Width(spec.Width), m_Height(spec.Height)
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

	void* GLFWWindow::GetNativeHandle() const
	{
		return m_Handle;
	}

	void GLFWWindow::FramebufferSizeCallback(GLFWwindow* handle, int width, int height)
	{
		auto* window = static_cast<GLFWWindow*>(glfwGetWindowUserPointer(handle));
		if (window == nullptr)
			return;

		window->m_Width = static_cast<std::uint32_t>(width > 0 ? width : 0);
		window->m_Height = static_cast<std::uint32_t>(height > 0 ? height : 0);
	}

	std::unique_ptr<Window> Window::Create(const WindowSpec& spec)
	{
		return std::make_unique<GLFWWindow>(spec);
	}

} // namespace Tension
