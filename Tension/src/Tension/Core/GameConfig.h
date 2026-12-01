#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace Tension
{

	// Settings for an exported game, stored as game.cfg beside the runtime executable.
	// Each line is "key value". Lines starting with # are comments. Unknown keys are errors.
	struct GameConfig
	{
		static constexpr const char* FileName = "game.cfg";

		std::string Title = "Tension Game";
		// Scene to load at start, relative to the config file.
		std::string StartScene = "data/main.tscene";
		std::uint32_t Width = 1280;
		std::uint32_t Height = 720;
		bool Fullscreen = false;
		bool VSync = true;

		std::string Write() const;
		static bool Parse(std::string_view text, GameConfig& config, std::string& error);
		bool Save(const std::filesystem::path& path, std::string& error) const;
		static bool Load(const std::filesystem::path& path, GameConfig& config, std::string& error);
	};

} // namespace Tension
