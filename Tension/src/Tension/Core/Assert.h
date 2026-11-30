#pragma once

#include "Tension/Core/Base.h"
#include "Tension/Core/Log.h"

#include <string_view>

namespace Tension
{

	class Assert
	{
	public:
		[[noreturn]] static void Fail(std::string_view expression, std::string_view file, int line,
									  std::string_view message);
	};

} // namespace Tension

#if defined(TN_ENABLE_ASSERTS)
#define TN_CORE_ASSERT(condition, ...)                                                                                 \
	do                                                                                                                 \
	{                                                                                                                  \
		if (!(condition))                                                                                              \
			::Tension::Assert::Fail(#condition, __FILE__, __LINE__, ::Tension::Log::Format(__VA_ARGS__));              \
	} while (0)
#else
#define TN_CORE_ASSERT(condition, ...) ((void)0)
#endif
