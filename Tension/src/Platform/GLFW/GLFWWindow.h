#pragma once

#include "Tension/Platform/Window.h"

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
		void* GetNativeHandle() const override;

	private:
		static void FramebufferSizeCallback(GLFWwindow* handle, int width, int height);

		GLFWwindow* m_Handle = nullptr;
		std::uint32_t m_Width = 0;
		std::uint32_t m_Height = 0;
	};

} // namespace Tension
