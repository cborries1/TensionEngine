#pragma once

#include "Tension/Platform/Window.h"

#include <array>
#include <chrono>
#include <cstdint>
#include <vector>

struct GLFWwindow;

namespace Tension
{

	class GLFWWindow : public Window
	{
	public:
		explicit GLFWWindow(const WindowSpec& spec);
		~GLFWWindow() override;

		void PollEvents() override;
		bool ShouldClose() const override;
		std::uint32_t GetWidth() const override;
		std::uint32_t GetHeight() const override;
		std::uint32_t GetLogicalWidth() const override;
		std::uint32_t GetLogicalHeight() const override;
		void* GetNativeHandle() const override;
		void SetTitle(const std::string& title) override;
		WindowCursor GetCursor() const override;
		bool IsKeyDown(WindowKey key) const override;
		void ConsumeInput(std::vector<WindowInputEvent>& events) override;
		bool PresentPixels(const std::uint8_t* rgba, std::uint32_t width, std::uint32_t height) override;

	private:
		static void FramebufferSizeCallback(GLFWwindow* handle, int width, int height);
		static void WindowSizeCallback(GLFWwindow* handle, int width, int height);
		static void MouseButtonCallback(GLFWwindow* handle, int button, int action, int mods);
		static void KeyCallback(GLFWwindow* handle, int key, int scancode, int action, int mods);
		static void CharCallback(GLFWwindow* handle, unsigned int codepoint);
		static void ScrollCallback(GLFWwindow* handle, double xOffset, double yOffset);

		void PushKey(WindowKey key, bool down);
		void PaceFrame();

		GLFWwindow* m_Handle = nullptr;
		std::uint32_t m_Width = 0;
		std::uint32_t m_Height = 0;
		std::uint32_t m_LogicalWidth = 0;
		std::uint32_t m_LogicalHeight = 0;
		std::vector<WindowInputEvent> m_Events;
		std::array<bool, static_cast<std::size_t>(WindowKey::Count)> m_KeyDown{};
		std::chrono::steady_clock::time_point m_NextPresent{};
		bool m_PresentClockStarted = false;
	};

} // namespace Tension
