#pragma once

#include "Tension/Platform/Window.h"

#include <cstdint>

struct GLFWwindow;

namespace Tension
{

	class GLFWWindow final : public Window
	{
	public:
		explicit GLFWWindow(const WindowSpec& spec);
		~GLFWWindow() override;

		GLFWWindow(const GLFWWindow&) = delete;
		GLFWWindow& operator=(const GLFWWindow&) = delete;

		void BeginInputFrame() override;
		void PollEvents() override;
		void WaitEvents(double timeoutSeconds) override;
		bool ShouldClose() const override;
		void SetShouldClose(bool close) override;

		std::uint32_t GetWidth() const override
		{
			return m_Width;
		}
		std::uint32_t GetHeight() const override
		{
			return m_Height;
		}
		float GetContentScale() const override;
		void* GetNativeHandle() const override
		{
			return m_Handle;
		}
		void SetTitle(const std::string& title) override;
		void SetFullscreen(bool fullscreen) override;
		bool IsFullscreen() const override
		{
			return m_Fullscreen;
		}
		void SetCursorLocked(bool locked) override;
		bool IsCursorLocked() const override
		{
			return m_CursorLocked;
		}

		const InputState& GetInput() const override
		{
			return m_Input;
		}

	private:
		static void FramebufferSizeCallback(GLFWwindow* handle, int width, int height);
		static void MouseButtonCallback(GLFWwindow* handle, int button, int action, int mods);
		static void KeyCallback(GLFWwindow* handle, int key, int scancode, int action, int mods);
		static void CursorPositionCallback(GLFWwindow* handle, double x, double y);
		static void ScrollCallback(GLFWwindow* handle, double xOffset, double yOffset);
		static void FocusCallback(GLFWwindow* handle, int focused);

		void RefreshSize();

		GLFWwindow* m_Handle = nullptr;
		std::uint32_t m_Width = 0;
		std::uint32_t m_Height = 0;
		InputState m_Input;
		bool m_Fullscreen = false;
		bool m_CursorLocked = false;
		int m_WindowedX = 0;
		int m_WindowedY = 0;
		int m_WindowedWidth = 0;
		int m_WindowedHeight = 0;
	};

} // namespace Tension
