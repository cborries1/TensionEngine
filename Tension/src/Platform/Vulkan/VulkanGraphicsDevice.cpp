#include "Tension/Platform/GraphicsDevice.h"

#include <nvrhi/vulkan.h>

namespace Tension
{

	namespace
	{

		class VulkanGraphicsDevice : public GraphicsDevice
		{
		public:
			GraphicsApi GetApi() const override
			{
				return GraphicsApi::Vulkan;
			}

			bool IsAcquired() const override
			{
				return m_Device.Get() != nullptr;
			}

		private:
			nvrhi::vulkan::DeviceHandle m_Device;
		};

	} // namespace

	std::unique_ptr<GraphicsDevice> GraphicsDevice::Create(GraphicsApi api)
	{
		switch (api)
		{
			case GraphicsApi::Vulkan:
				return std::make_unique<VulkanGraphicsDevice>();
		}

		return nullptr;
	}

} // namespace Tension
