#pragma once

#include "Tension/Core/GameConfig.h"

#include <filesystem>
#include <string>

namespace Tension::Editor
{

	struct GameExportRequest
	{
		// The folder that holds the game's scenes, scripts, and assets. Everything under it is copied.
		std::filesystem::path ProjectDirectory;
		// The saved scene the game starts with. Must be inside ProjectDirectory.
		std::filesystem::path StartScene;
		std::filesystem::path OutputDirectory;
		std::filesystem::path RuntimeExecutable;
		GameConfig Config;
	};

	struct GameExportResult
	{
		bool Ok = false;
		std::string Error;
		std::filesystem::path Executable;
		std::size_t FilesCopied = 0;
	};

	// Builds a folder that runs the game without the editor:
	//   <Title>.exe        the runtime, renamed after the game
	//   game.cfg           title, window size, and the start scene
	//   data/...           a copy of the project directory
	// Scene paths are relative to their scene file, so they keep working inside data/.
	// Editor files (.log, .ini) and the output directory itself are not copied.
	GameExportResult ExportGame(const GameExportRequest& request);

	// A file name made from a game title: letters, digits, spaces, '-' and '_' are kept.
	std::string ExecutableName(const std::string& title);

} // namespace Tension::Editor
