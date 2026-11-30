#pragma once

#include "Tension/Renderer/RenderWorld.h"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

namespace Tension
{

	enum class GraphicsApi
	{
		Vulkan
	};

	// Owns an NVRHI device for one graphics API.
	// Create constructs the owner only. It does not create a Vulkan instance or device.
	// TryAcquire creates one when a Vulkan physical device is available.
	// PBR draws go through ExecutePbrFrame and do not run until the device is acquired.
	class GraphicsDevice
	{
	public:
		virtual ~GraphicsDevice() = default;

		virtual GraphicsApi GetApi() const = 0;
		virtual bool IsAcquired() const = 0;
		virtual bool TryAcquire() = 0;
		virtual std::string_view AcquireError() const = 0;
		virtual bool CompilePbrShaders(std::string& error) = 0;
		virtual GpuSubmitStatus ExecutePbrFrame(const RenderWorld& world, const PreparedFrame& frame,
												std::string& error) = 0;

		// Copies the tonemapped image from the last submitted frame.
		// rgba is tightly packed, 4 bytes per pixel, top-left origin, and width * height pixels.
		virtual bool ReadPresentedImage(std::uint8_t* rgba, std::uint32_t width, std::uint32_t height,
										std::string& error) = 0;

		static std::unique_ptr<GraphicsDevice> Create(GraphicsApi api);
	};

} // namespace Tension
