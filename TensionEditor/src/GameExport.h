#pragma once

#include "Tension/Scene/Scene.h"

#include <filesystem>
#include <string>

namespace Tension::Editor
{

	struct GameExportRequest
	{
		const Scene* Source = nullptr;
		std::filesystem::path AssetRoot;
		std::filesystem::path OutputDirectory;
		std::filesystem::path RuntimeExecutable;
	};

	struct GameExportResult
	{
		bool Ok = false;
		std::string Error;
		std::filesystem::path Executable;
		std::filesystem::path SceneFile;
	};

	// Copies a runtime executable and writes game.tscene beside it.
	// Mesh assets are copied under assets/ and the scene paths are rewritten to match.
	// The runtime has no editor commands. Launching it plays game.tscene.
	GameExportResult ExportGame(const GameExportRequest& request);

} // namespace Tension::Editor
