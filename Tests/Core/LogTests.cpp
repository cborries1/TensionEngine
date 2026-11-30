#include <doctest/doctest.h>

#include "Tension/Core/Log.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

TEST_CASE("Log file receives a line beside the chosen path")
{
	const std::filesystem::path path = std::filesystem::temp_directory_path() / "tension-log" / "TensionEditor.log";
	std::filesystem::remove(path);
	Tension::Log::SetFile(path);
	Tension::Log::Write(Tension::LogLevel::Error, Tension::LogChannel::Core, "device lost");

	std::ifstream file(path);
	const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	CHECK(text.find("device lost") != std::string::npos);
	CHECK(text.find("[error]") != std::string::npos);
	Tension::Log::SetFile({});
}

TEST_CASE("Log sink receives the message without owning the file")
{
	std::string received;
	Tension::Log::SetSink([](Tension::LogLevel, Tension::LogChannel, std::string_view message, void* user)
						  { *static_cast<std::string*>(user) = std::string(message); }, &received);
	Tension::Log::Write(Tension::LogLevel::Warn, Tension::LogChannel::App, "viewport fault");
	CHECK(received == "viewport fault");
	Tension::Log::SetSink(nullptr, nullptr);
}
