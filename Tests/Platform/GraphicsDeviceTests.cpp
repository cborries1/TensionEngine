#include <doctest/doctest.h>

#include "Tension/Platform/GraphicsDevice.h"

TEST_CASE("Vulkan graphics device construction does not acquire a device")
{
	const std::unique_ptr<Tension::GraphicsDevice> device =
		Tension::GraphicsDevice::Create(Tension::GraphicsApi::Vulkan);

	REQUIRE(device != nullptr);
	CHECK(device->GetApi() == Tension::GraphicsApi::Vulkan);
	CHECK_FALSE(device->IsAcquired());
}
