#pragma once

#include <string>

namespace Tension
{

	// Runs a function and keeps the process alive when that function fails.
	// A C++ exception is caught on every platform. A structured exception is caught on Windows.
	class FaultGuard
	{
	public:
		static bool Run(void (*function)(void*), void* data, std::string& error);
	};

} // namespace Tension
