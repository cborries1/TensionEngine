#pragma once

#if defined(_WIN32)
#define TN_PLATFORM_WINDOWS 1
#elif defined(__APPLE__)
#define TN_PLATFORM_MACOS 1
#elif defined(__linux__)
#define TN_PLATFORM_LINUX 1
#else
#error Tension supports Windows, macOS, and Linux.
#endif

#if !defined(NDEBUG)
#define TN_ENABLE_ASSERTS 1
#endif
