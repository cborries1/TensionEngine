#include <doctest/doctest.h>

#include "Tension/Core/GameConfig.h"

#include <filesystem>

TEST_CASE("Game config round-trips through text and a file")
{
	Tension::GameConfig config;
	config.Title = "Space \"Rocks\"";
	config.StartScene = "data/levels/one.tscene";
	config.Width = 1920;
	config.Height = 1080;
	config.Fullscreen = true;
	config.VSync = false;

	Tension::GameConfig parsed;
	std::string error;
	REQUIRE(Tension::GameConfig::Parse(config.Write(), parsed, error));
	CHECK(parsed.Title == config.Title);
	CHECK(parsed.StartScene == config.StartScene);
	CHECK(parsed.Width == 1920);
	CHECK(parsed.Height == 1080);
	CHECK(parsed.Fullscreen);
	CHECK_FALSE(parsed.VSync);

	const std::filesystem::path path = std::filesystem::temp_directory_path() / "tension-game.cfg";
	REQUIRE(config.Save(path, error));
	Tension::GameConfig loaded;
	REQUIRE(Tension::GameConfig::Load(path, loaded, error));
	CHECK(loaded.Title == config.Title);
}

TEST_CASE("Game config rejects bad lines with the line number")
{
	Tension::GameConfig config;
	std::string error;
	CHECK_FALSE(Tension::GameConfig::Parse("title Game\nspeed 3\n", config, error));
	CHECK(error.find("line 2") != std::string::npos);
	CHECK(error.find("speed") != std::string::npos);

	CHECK_FALSE(Tension::GameConfig::Parse("width wide\n", config, error));
	CHECK_FALSE(Tension::GameConfig::Parse("width 0\n", config, error));
	CHECK_FALSE(Tension::GameConfig::Parse("fullscreen maybe\n", config, error));
	CHECK_FALSE(Tension::GameConfig::Parse("title\n", config, error));
	CHECK_FALSE(Tension::GameConfig::Parse("start-scene \"\"\n", config, error));

	// Comments, blank lines, and defaults.
	REQUIRE(Tension::GameConfig::Parse("# comment\n\nfullscreen true\r\n", config, error));
	CHECK(config.Fullscreen);
	CHECK(config.Width == 1280);
	CHECK_FALSE(
		Tension::GameConfig::Load(std::filesystem::temp_directory_path() / "missing-tension.cfg", config, error));
}
