#include <doctest/doctest.h>

#include "Tension/Core/FaultGuard.h"

#include <stdexcept>
#include <string>

namespace
{

	void ThrowDevice(void* data)
	{
		(void)data;
		throw std::runtime_error("Vulkan device lost");
	}

	void ReturnNormally(void* data)
	{
		*static_cast<int*>(data) += 1;
	}

} // namespace

TEST_CASE("Fault guard reports a thrown exception and returns")
{
	std::string error;
	CHECK_FALSE(Tension::FaultGuard::Run(&ThrowDevice, nullptr, error));
	CHECK(error.find("Vulkan device lost") != std::string::npos);
}

TEST_CASE("Fault guard returns after a function that completes")
{
	int value = 1;
	std::string error = "stale";
	CHECK(Tension::FaultGuard::Run(&ReturnNormally, &value, error));
	CHECK(value == 2);
	CHECK(error.empty());
}
