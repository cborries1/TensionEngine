#pragma once

#include <memory>

namespace Tension
{

	enum class GraphicsApi
	{
		Vulkan
	};

	// Owns an NVRHI device for one graphics API.
	// Create constructs the owner only. It does not create a Vulkan instance or device.
	class GraphicsDevice
	{
	public:
		virtual ~GraphicsDevice() = default;

		virtual GraphicsApi GetApi() const = 0;
		virtual bool IsAcquired() const = 0;

		static std::unique_ptr<GraphicsDevice> Create(GraphicsApi api);
	};

} // namespace Tension
