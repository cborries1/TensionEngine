#include <doctest/doctest.h>

#include "RuntimeLayer.h"

#include "Tension/Core/Application.h"
#include "Tension/Scene/SceneDocument.h"
#include "TensionTestPaths.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#if !defined(_WIN32)
#include <sys/wait.h>
#endif

TEST_CASE("Runtime layer plays a scene and keeps editing out of the simulation")
{
	const std::filesystem::path path = std::filesystem::temp_directory_path() / "tension-runtime-play.tscene";
	{
		Tension::Scene scene;
		const Tension::Entity drop = scene.CreateEntity("Drop");
		scene.SetTranslation(drop, {0.0f, 4.0f, 0.0f});
		scene.AddRigidBody(drop, Tension::BodyType::Dynamic);
		Tension::BoxColliderComponent box;
		box.HalfExtents = {0.5f, 0.5f, 0.5f};
		scene.SetBoxCollider(drop, box);
		scene.SetScript(drop, "function OnUpdate(dt)\n"
							  "  local x, y, z = Tension.GetPosition(entity)\n"
							  "  Tension.SetPosition(entity, x + 1, y, z)\n"
							  "end\n");
		const Tension::SceneDocumentResult saved = Tension::SceneDocument::Save(scene, path);
		REQUIRE(saved.Ok);
	}

	Tension::ApplicationSpec spec;
	spec.Name = "Runtime Layer Test";
	spec.Headless = true;
	spec.MaxFrames = 1;

	Tension::Application application(spec);
	auto layer = std::make_unique<Tension::RuntimeLayer>(path);
	Tension::RuntimeLayer* runtime = layer.get();
	application.PushLayer(std::move(layer));
	runtime->OnUpdate(Tension::Timestep(Tension::Scene::PhysicsStepSeconds));
	runtime->OnUpdate(Tension::Timestep(Tension::Scene::PhysicsStepSeconds));

	CHECK(runtime->GetLastError().empty());
	const Tension::Entity drop = runtime->GetScene().FindEntity("Drop");
	REQUIRE(drop);
	CHECK(runtime->GetScene().GetTranslation(drop).x == doctest::Approx(1.0f).epsilon(0.05f));
	CHECK(runtime->GetScene().GetTranslation(drop).y < 4.0f);
}

TEST_CASE("Runtime layer rejects a scene that cannot be read")
{
	const std::filesystem::path path = std::filesystem::temp_directory_path() / "tension-runtime-bad.tscene";
	{
		std::ofstream file(path);
		file << "not a scene\n";
	}

	Tension::ApplicationSpec spec;
	spec.Name = "Runtime Bad Scene";
	spec.Headless = true;
	spec.MaxFrames = 2;

	Tension::Application application(spec);
	application.PushLayer(std::make_unique<Tension::RuntimeLayer>(path));
	application.Run();

	CHECK(application.GetExitCode() == 1);
	CHECK(application.GetFrameIndex() == 1);
}

TEST_CASE("Runtime executable plays game.tscene beside itself")
{
	const std::filesystem::path directory = std::filesystem::temp_directory_path() / "tension-runtime-adjacent";
	std::filesystem::remove_all(directory);
	std::filesystem::create_directories(directory);

	const std::filesystem::path executable = directory / std::filesystem::path(TENSION_RUNTIME_EXECUTABLE).filename();
	std::filesystem::copy_file(TENSION_RUNTIME_EXECUTABLE, executable,
							   std::filesystem::copy_options::overwrite_existing);
	std::filesystem::permissions(executable, std::filesystem::status(TENSION_RUNTIME_EXECUTABLE).permissions() |
												 std::filesystem::perms::owner_exec);

	const std::filesystem::path marker = directory / "played.txt";
	Tension::Scene scene;
	const Tension::Entity drop = scene.CreateEntity("Drop");
	scene.SetTranslation(drop, {0.0f, 3.0f, 0.0f});
	scene.AddRigidBody(drop, Tension::BodyType::Dynamic);
	const std::string source = "function OnUpdate(dt)\n"
							   "  local file = io.open([[" +
							   marker.string() +
							   "]], \"w\")\n"
							   "  if file then file:write(\"played\") file:close() end\n"
							   "end\n";
	scene.SetScript(drop, source);
	const Tension::SceneDocumentResult saved = Tension::SceneDocument::Save(scene, directory / "game.tscene");
	REQUIRE(saved.Ok);

	const std::string command = "\"" + executable.string() + "\" --headless --frames 3";
	const int status = std::system(command.c_str());
	REQUIRE(status >= 0);
#if defined(_WIN32)
	CHECK(status == 0);
#else
	CHECK(WIFEXITED(status));
	CHECK(WEXITSTATUS(status) == 0);
#endif

	std::ifstream played(marker);
	std::string text;
	std::getline(played, text);
	CHECK(text == "played");
}
