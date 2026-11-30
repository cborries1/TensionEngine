#include "Tension/Core/Log.h"

#include <chrono>
#include <iostream>
#include <mutex>

namespace Tension
{

	namespace
	{

		LogLevel s_Level = LogLevel::Info;
		std::mutex s_LogMutex;

		const char* LevelName(LogLevel level)
		{
			switch (level)
			{
				case LogLevel::Trace:
					return "trace";
				case LogLevel::Info:
					return "info";
				case LogLevel::Warn:
					return "warn";
				case LogLevel::Error:
					return "error";
			}

			return "unknown";
		}

		const char* ChannelName(LogChannel channel)
		{
			switch (channel)
			{
				case LogChannel::Core:
					return "CORE";
				case LogChannel::App:
					return "APP";
			}

			return "APP";
		}

		std::string Timestamp()
		{
			const auto now = std::chrono::system_clock::now();
			return std::format("{:%H:%M:%S}", std::chrono::floor<std::chrono::seconds>(now));
		}

	} // namespace

	void Log::SetLevel(LogLevel level)
	{
		std::lock_guard<std::mutex> lock(s_LogMutex);
		s_Level = level;
	}

	LogLevel Log::GetLevel()
	{
		std::lock_guard<std::mutex> lock(s_LogMutex);
		return s_Level;
	}

	void Log::Write(LogLevel level, LogChannel channel, std::string_view message)
	{
		std::lock_guard<std::mutex> lock(s_LogMutex);
		if (static_cast<unsigned char>(level) < static_cast<unsigned char>(s_Level))
			return;

		std::ostream& stream = level == LogLevel::Error ? std::cerr : std::cout;
		stream << '[' << Timestamp() << "] [" << ChannelName(channel) << "] [" << LevelName(level) << "] " << message
			   << '\n';
	}

} // namespace Tension
