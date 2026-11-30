#include "Tension/Core/Log.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <exception>
#include <fstream>
#include <iostream>
#include <mutex>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

namespace Tension
{

	namespace
	{

		LogLevel s_Level = LogLevel::Info;
		std::mutex s_LogMutex;
		std::ofstream s_LogFile;
#if defined(_WIN32)
		wchar_t s_LogPath[1024] = {};
#else
		char s_LogPath[1024] = {};
#endif
		Log::Sink s_Sink = nullptr;
		void* s_SinkUser = nullptr;
		bool s_CrashDialog = false;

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

		void RememberPath(const std::filesystem::path& path)
		{
#if defined(_WIN32)
			const std::wstring text = path.wstring();
			const std::size_t count = std::min(text.size(), (sizeof(s_LogPath) / sizeof(s_LogPath[0])) - 1);
			std::wmemcpy(s_LogPath, text.data(), count);
			s_LogPath[count] = L'\0';
#else
			const std::string text = path.string();
			const std::size_t count = std::min(text.size(), sizeof(s_LogPath) - 1);
			std::memcpy(s_LogPath, text.data(), count);
			s_LogPath[count] = '\0';
#endif
		}

		std::FILE* OpenAppend()
		{
#if defined(_WIN32)
			if (s_LogPath[0] == L'\0')
				return nullptr;

			std::FILE* file = nullptr;
			if (_wfopen_s(&file, s_LogPath, L"ab") != 0)
				return nullptr;
			return file;
#else
			if (s_LogPath[0] == '\0')
				return nullptr;
			return std::fopen(s_LogPath, "ab");
#endif
		}

		void AppendRaw(std::string_view message)
		{
			std::FILE* file = OpenAppend();
			if (file == nullptr)
				return;

			std::fwrite(message.data(), 1, message.size(), file);
			std::fputc('\n', file);
			std::fflush(file);
			std::fclose(file);
		}

		void ShowDialog(const char* message)
		{
#if defined(_WIN32)
			MessageBoxA(nullptr, message, "Tension", MB_OK | MB_ICONERROR);
#else
			(void)message;
#endif
		}

		std::filesystem::path ExecutablePath()
		{
#if defined(_WIN32)
			std::wstring buffer(32768, L'\0');
			const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
			if (length == 0 || length >= buffer.size())
				return {};
			buffer.resize(length);
			return std::filesystem::path(buffer);
#elif defined(__APPLE__)
			char buffer[4096] = {};
			std::uint32_t size = sizeof(buffer);
			if (_NSGetExecutablePath(buffer, &size) != 0)
				return {};
			return std::filesystem::path(buffer);
#else
			std::error_code error;
			const std::filesystem::path linked = std::filesystem::read_symlink("/proc/self/exe", error);
			if (error || linked.empty())
				return {};
			return linked;
#endif
		}

#if defined(_WIN32)
		LONG WINAPI UnhandledException(EXCEPTION_POINTERS* info)
		{
			const unsigned code = info != nullptr && info->ExceptionRecord != nullptr
									  ? static_cast<unsigned>(info->ExceptionRecord->ExceptionCode)
									  : 0u;
			const std::string message =
				std::format("Unhandled exception {:#x}. See the log beside the executable.", code);
			AppendRaw(message);
			if (s_CrashDialog)
				ShowDialog(message.c_str());
			return EXCEPTION_EXECUTE_HANDLER;
		}
#endif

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

	void Log::SetFile(const std::filesystem::path& path)
	{
		std::lock_guard<std::mutex> lock(s_LogMutex);
		if (s_LogFile.is_open())
			s_LogFile.close();
		s_LogPath[0] = '\0';
		if (path.empty())
			return;

		std::error_code error;
		if (path.has_parent_path())
			std::filesystem::create_directories(path.parent_path(), error);

		s_LogFile.open(path, std::ios::out | std::ios::app);
		if (!s_LogFile.is_open())
			return;

		RememberPath(path);
	}

	std::filesystem::path Log::FilePath()
	{
		std::lock_guard<std::mutex> lock(s_LogMutex);
		return std::filesystem::path(s_LogPath);
	}

	void Log::OpenBesideExecutable()
	{
		const std::filesystem::path executable = ExecutablePath();
		if (executable.empty())
			return;

		const std::filesystem::path logPath = executable.parent_path() / (executable.stem().string() + ".log");
		SetFile(logPath);
		Write(LogLevel::Info, LogChannel::Core, "Log file " + logPath.string());
	}

	void Log::InstallCrashHandler(bool dialog)
	{
		s_CrashDialog = dialog;
		std::set_terminate(
			[]()
			{
				constexpr const char* message = "The process terminated. See the log beside the executable.";
				AppendRaw(message);
				if (s_CrashDialog)
					ShowDialog(message);
				std::abort();
			});
#if defined(_WIN32)
		SetUnhandledExceptionFilter(UnhandledException);
#endif
	}

	void Log::ReportFatal(std::string_view message, bool dialog)
	{
		Write(LogLevel::Error, LogChannel::Core, message);
		AppendRaw(message);
		if (dialog)
			ShowDialog(std::string(message).c_str());
	}

	void Log::SetSink(Sink sink, void* user)
	{
		std::lock_guard<std::mutex> lock(s_LogMutex);
		s_Sink = sink;
		s_SinkUser = user;
	}

	void Log::Write(LogLevel level, LogChannel channel, std::string_view message)
	{
		std::lock_guard<std::mutex> lock(s_LogMutex);
		if (static_cast<unsigned char>(level) < static_cast<unsigned char>(s_Level))
			return;

		const std::string line =
			std::format("[{}] [{}] [{}] {}", Timestamp(), ChannelName(channel), LevelName(level), message);
		std::ostream& stream = level == LogLevel::Error ? std::cerr : std::cout;
		stream << line << '\n';
		if (s_LogFile.is_open())
		{
			s_LogFile << line << '\n';
			s_LogFile.flush();
		}

		if (s_Sink != nullptr)
			s_Sink(level, channel, message, s_SinkUser);
	}

} // namespace Tension
