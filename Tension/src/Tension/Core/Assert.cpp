#include "Tension/Core/Assert.h"

#include <cstdlib>

namespace Tension
{

	void Assert::Fail(std::string_view expression, std::string_view file, int line, std::string_view message)
	{
		Log::Write(LogLevel::Error, LogChannel::Core,
				   Log::Format("Assertion failed: {} ({}) at {}:{}", expression, message, file, line));
		std::abort();
	}

} // namespace Tension
