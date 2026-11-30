#include "Tension/Audio/AudioDevice.h"

#include <miniaudio.h>

namespace Tension
{

	AudioDevice::LibraryVersion AudioDevice::GetLibraryVersion()
	{
		LibraryVersion version;
		version.Major = MA_VERSION_MAJOR;
		version.Minor = MA_VERSION_MINOR;
		version.Revision = MA_VERSION_REVISION;
		return version;
	}

} // namespace Tension
