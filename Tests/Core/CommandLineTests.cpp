#include <doctest/doctest.h>

#include "Tension/Core/Application.h"
#include "Tension/Core/CommandLine.h"
#include "Tension/Core/Version.h"

TEST_CASE("Command line reads flags and unsigned options")
{
	char arg0[] = "TensionEditor";
	char arg1[] = "--headless";
	char arg2[] = "--frames";
	char arg3[] = "12";
	char* argv[] = {arg0, arg1, arg2, arg3};

	const Tension::CommandLine commandLine(4, argv);
	CHECK(commandLine.HasFlag("--headless"));
	CHECK_FALSE(commandLine.HasFlag("--missing"));

	const std::optional<std::uint64_t> frames = commandLine.GetUInt64("--frames");
	REQUIRE(frames.has_value());
	CHECK(*frames == 12);
	CHECK_FALSE(commandLine.GetUInt64("--missing").has_value());

	char sceneFlag[] = "--scene";
	char sceneValue[] = "game.tscene";
	char* sceneArgv[] = {arg0, sceneFlag, sceneValue};
	const Tension::CommandLine sceneLine(3, sceneArgv);
	const std::optional<std::string> scene = sceneLine.GetString("--scene");
	REQUIRE(scene.has_value());
	CHECK(*scene == "game.tscene");
	CHECK_FALSE(sceneLine.GetString("--missing").has_value());
}

TEST_CASE("Invalid frame counts are rejected")
{
	char arg0[] = "TensionRuntime";
	char arg1[] = "--frames";
	char arg2[] = "nope";
	char* argv[] = {arg0, arg1, arg2};

	const Tension::CommandLine commandLine(3, argv);
	CHECK_FALSE(commandLine.GetUInt64("--frames").has_value());
}

TEST_CASE("Application spec defaults headless hosts to one frame")
{
	char arg0[] = "TensionEditor";
	char arg1[] = "--headless";
	char* headlessArgv[] = {arg0, arg1};
	const Tension::ApplicationSpec headless =
		Tension::ApplicationSpec::FromCommandLine("Tension Editor", 2, headlessArgv);
	CHECK(headless.Headless);
	CHECK(headless.MaxFrames == 1);
	CHECK(headless.Name == "Tension Editor");

	char framesFlag[] = "--frames";
	char framesValue[] = "4";
	char* framedArgv[] = {arg0, arg1, framesFlag, framesValue};
	const Tension::ApplicationSpec framed = Tension::ApplicationSpec::FromCommandLine("Tension Editor", 4, framedArgv);
	CHECK(framed.MaxFrames == 4);

	char* windowedArgv[] = {arg0};
	const Tension::ApplicationSpec windowed =
		Tension::ApplicationSpec::FromCommandLine("Tension Runtime", 1, windowedArgv);
	CHECK_FALSE(windowed.Headless);
	CHECK(windowed.MaxFrames == 0);
}

TEST_CASE("Engine version matches the CMake project version")
{
	CHECK(Tension::GetVersionString() == "0.1.0");
	CHECK(TN_VERSION_MAJOR == 0);
	CHECK(TN_VERSION_MINOR == 1);
	CHECK(TN_VERSION_PATCH == 0);
}
