#pragma once

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

namespace Tension
{

	class Window;

	struct GraphicsContextSpec
	{
		// The window to present to. A null window creates an offscreen device with no swapchain.
		Window* TargetWindow = nullptr;
		bool VSync = true;
		// Enables VK_LAYER_KHRONOS_validation when the layer is installed. Missing layers are not an error.
		bool Validation = false;
	};

	// The GPU device and, for a window, its swapchain. Vulkan is loaded at run time, so a machine
	// without a Vulkan driver gets an error from Create instead of failing to start.
	//
	// A frame is BeginFrame, any number of command lists executed on GetDevice(), then Present.
	// At most MaxFramesInFlight frames are queued on the GPU.
	class GraphicsContext
	{
	public:
		static constexpr std::uint32_t MaxFramesInFlight = 2;

		static std::unique_ptr<GraphicsContext> Create(const GraphicsContextSpec& spec, std::string& error);

		virtual ~GraphicsContext() = default;

		virtual nvrhi::IDevice* GetDevice() const = 0;
		virtual std::string_view GetAdapterName() const = 0;
		virtual bool HasSwapchain() const = 0;

		// Acquires the next swapchain image. Returns false when the window has no drawable area
		// or the swapchain could not be recreated. A context without a swapchain always returns true.
		virtual bool BeginFrame() = 0;
		virtual void Present() = 0;

		// Valid between BeginFrame and Present on a context with a swapchain.
		virtual nvrhi::ITexture* GetBackBuffer() const = 0;
		virtual nvrhi::IFramebuffer* GetBackBufferFramebuffer() const = 0;
		virtual std::uint32_t GetBackBufferWidth() const = 0;
		virtual std::uint32_t GetBackBufferHeight() const = 0;

		virtual void SetVSync(bool enabled) = 0;
		virtual bool IsVSync() const = 0;
		virtual void WaitIdle() = 0;

		// Validation and driver messages reported since the last call.
		virtual std::string TakeErrors() = 0;
	};

} // namespace Tension
