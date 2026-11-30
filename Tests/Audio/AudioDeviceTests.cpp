#include <doctest/doctest.h>

#include "Tension/Audio/AudioDevice.h"

TEST_CASE("Audio library version is the pinned miniaudio release")
{
	const Tension::AudioDevice::LibraryVersion version = Tension::AudioDevice::GetLibraryVersion();

	CHECK(version.Major == 0);
	CHECK(version.Minor == 11);
	CHECK(version.Revision == 26);
}
