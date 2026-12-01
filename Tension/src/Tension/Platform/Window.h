#pragma once

#include "Tension/Core/Input.h"

#include <cstdint>
#include <memory>
#include <string>

namespace Tension
{

	struct WindowSpec
	{
		std::string Title = "Tension";
		std::uint32_t Width = 1280;
		std::uint32_t Height = 720;
		bool Maximized = false;
		bool Fullscreen = false;
	};

	// A desktop window. Rendering goes through GraphicsContext, which creates a swapchain for it.
	// Width and height are framebuffer pixels. Input is tracked per frame: call BeginInputFrame
	// before PollEvents so pressed and released edges cover exactly one frame.
	class Window
	{
	public:
		virtual ~Window() = default;

		virtual void BeginInputFrame() = 0;
		virtual void PollEvents() = 0;
		// Blocks until an event arrives or the timeout passes. Used while minimized.
		virtual void WaitEvents(double timeoutSeconds) = 0;
		virtual bool ShouldClose() const = 0;
		// Sets or clears the close request. A layer clears it to keep the window open, for example to
		// ask about unsaved changes.
		virtual void SetShouldClose(bool close) = 0;

		virtual std::uint32_t GetWidth() const = 0;
		virtual std::uint32_t GetHeight() const = 0;
		// Ratio of framebuffer pixels to window coordinates. 2 on a typical Retina display.
		virtual float GetContentScale() const = 0;
		virtual void* GetNativeHandle() const = 0;
		virtual void SetTitle(const std::string& title) = 0;
		virtual void SetFullscreen(bool fullscreen) = 0;
		virtual bool IsFullscreen() const = 0;
		// Hides and locks the cursor for mouse-look style controls.
		virtual void SetCursorLocked(bool locked) = 0;
		virtual bool IsCursorLocked() const = 0;

		// Mouse position is in framebuffer pixels from the top-left of the window.
		virtual const InputState& GetInput() const = 0;

		static std::unique_ptr<Window> Create(const WindowSpec& spec);
	};

} // namespace Tension
