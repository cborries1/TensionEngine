#pragma once

#include <filesystem>
#include <format>
#include <string>
#include <string_view>
#include <utility>

namespace Tension
{

	enum class LogLevel : unsigned char
	{
		Trace = 0,
		Info,
		Warn,
		Error
	};

	enum class LogChannel
	{
		Core,
		App
	};

	class Log
	{
	public:
		static void SetLevel(LogLevel level);
		static LogLevel GetLevel();

		// Appends every line to this file and flushes it. An empty path closes the file.
		static void SetFile(const std::filesystem::path& path);
		static std::filesystem::path FilePath();

		// Opens `<directory of this process>/<executable stem>.log`.
		static void OpenBesideExecutable();

		// dialog is used on Windows for a GUI process. Headless runs pass false so a test cannot block on a message box.
		static void InstallCrashHandler(bool dialog);
		static void ReportFatal(std::string_view message, bool dialog);

		using Sink = void (*)(LogLevel level, LogChannel channel, std::string_view message, void* user);
		static void SetSink(Sink sink, void* user);

		template <typename... Args> static std::string Format(std::format_string<Args...> format, Args&&... args)
		{
			return std::format(format, std::forward<Args>(args)...);
		}

		static void Write(LogLevel level, LogChannel channel, std::string_view message);
	};

} // namespace Tension

#define TN_CORE_TRACE(...)                                                                                             \
	::Tension::Log::Write(::Tension::LogLevel::Trace, ::Tension::LogChannel::Core, ::Tension::Log::Format(__VA_ARGS__))
#define TN_CORE_INFO(...)                                                                                              \
	::Tension::Log::Write(::Tension::LogLevel::Info, ::Tension::LogChannel::Core, ::Tension::Log::Format(__VA_ARGS__))
#define TN_CORE_WARN(...)                                                                                              \
	::Tension::Log::Write(::Tension::LogLevel::Warn, ::Tension::LogChannel::Core, ::Tension::Log::Format(__VA_ARGS__))
#define TN_CORE_ERROR(...)                                                                                             \
	::Tension::Log::Write(::Tension::LogLevel::Error, ::Tension::LogChannel::Core, ::Tension::Log::Format(__VA_ARGS__))

#define TN_TRACE(...)                                                                                                  \
	::Tension::Log::Write(::Tension::LogLevel::Trace, ::Tension::LogChannel::App, ::Tension::Log::Format(__VA_ARGS__))
#define TN_INFO(...)                                                                                                   \
	::Tension::Log::Write(::Tension::LogLevel::Info, ::Tension::LogChannel::App, ::Tension::Log::Format(__VA_ARGS__))
#define TN_WARN(...)                                                                                                   \
	::Tension::Log::Write(::Tension::LogLevel::Warn, ::Tension::LogChannel::App, ::Tension::Log::Format(__VA_ARGS__))
#define TN_ERROR(...)                                                                                                  \
	::Tension::Log::Write(::Tension::LogLevel::Error, ::Tension::LogChannel::App, ::Tension::Log::Format(__VA_ARGS__))
