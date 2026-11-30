#pragma once

namespace Tension
{

	class AudioDevice
	{
	public:
		struct LibraryVersion
		{
			int Major = 0;
			int Minor = 0;
			int Revision = 0;
		};

		static LibraryVersion GetLibraryVersion();
	};

} // namespace Tension
