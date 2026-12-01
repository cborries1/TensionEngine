#include <doctest/doctest.h>

#include "EditorSession.h"
#include "GameExport.h"
#include "TensionTestPaths.h"

#include "Tension/Core/GameConfig.h"

#include <filesystem>
#include <fstream>

namespace
{

	void WriteFile(const std::filesystem::path& path, const char* text)
	{
		std::filesystem::create_directories(path.parent_path());
		std::ofstream file(path, std::ios::binary);
		file << text;
	}

} // namespace

TEST_CASE("Export copies the project, the runtime, and a game config")
{
	const std::filesystem::path root = std::filesystem::temp_directory_path() / "tension-export";
	std::filesystem::remove_all(root);
	const std::filesystem::path project = root / "Project";
	WriteFile(project / "scripts" / "player.lua", "function OnUpdate(dt) end\n");
	WriteFile(project / "sounds" / "jump.wav", "not really audio");
	WriteFile(project / "editor.log", "skip me");

	Tension::Editor::EditorSession session;
	session.SetAssetRoot(project);
	REQUIRE(session.CreateShape(Tension::PrimitiveShape::Cube));
	REQUIRE(session.SetScriptFile(project / "scripts" / "player.lua"));

	Tension::GameConfig config;
	config.Title = "Rock: Paper/Scissors!";
	config.Width = 800;
	config.Height = 600;

	// Export needs a saved scene.
	CHECK_FALSE(session.ExportRuntime(root / "Build", TENSION_RUNTIME_EXECUTABLE, config));
	CHECK(session.GetLastError().find("Save") != std::string::npos);

	// The scene's folder is the project: everything beside and below it is exported.
	REQUIRE(session.Save(project / "main.tscene"));
	// Unsaved edits are saved first, so the export always plays what the editor shows.
	REQUIRE(session.CreateEntity("AddedAfterSave"));
	REQUIRE(session.ExportRuntime(root / "Build", TENSION_RUNTIME_EXECUTABLE, config));
	CHECK_FALSE(session.IsDirty());

	const std::filesystem::path build = root / "Build";
	const std::string executable = Tension::Editor::ExecutableName(config.Title) +
								   std::filesystem::path(TENSION_RUNTIME_EXECUTABLE).extension().string();
	CHECK(executable.starts_with("Rock PaperScissors"));
	CHECK(std::filesystem::is_regular_file(build / executable));
	CHECK(std::filesystem::is_regular_file(build / "data" / "main.tscene"));
	CHECK(std::filesystem::is_regular_file(build / "data" / "scripts" / "player.lua"));
	CHECK(std::filesystem::is_regular_file(build / "data" / "sounds" / "jump.wav"));
	CHECK_FALSE(std::filesystem::exists(build / "data" / "editor.log"));

	Tension::GameConfig written;
	std::string error;
	REQUIRE(Tension::GameConfig::Load(build / Tension::GameConfig::FileName, written, error));
	CHECK(written.Title == config.Title);
	CHECK(written.Width == 800);
	CHECK(written.StartScene == "data/main.tscene");

	// Exporting into the project would copy the export into itself.
	const bool exportedIntoProject = session.ExportRuntime(project / "Build", TENSION_RUNTIME_EXECUTABLE, config);
	CHECK(exportedIntoProject);
	CHECK_FALSE(std::filesystem::exists(project / "Build" / "data" / "Build"));
	CHECK_FALSE(session.ExportRuntime(root, TENSION_RUNTIME_EXECUTABLE, config));
}

TEST_CASE("Executable names keep letters, digits, spaces, dashes, and underscores")
{
	CHECK(Tension::Editor::ExecutableName("My Game") == "My Game");
	CHECK(Tension::Editor::ExecutableName("  a/b\\c:d  ") == "abcd");
	CHECK(Tension::Editor::ExecutableName("snake_case-ok") == "snake_case-ok");
	CHECK(Tension::Editor::ExecutableName("???") == "Game");
}
