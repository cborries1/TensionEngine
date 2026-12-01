#include <doctest/doctest.h>

#include "EditorCommands.h"
#include "EditorConsole.h"
#include "EditorLayer.h"
#include "EditorSession.h"

#include "Tension/Core/Application.h"
#include "Tension/Core/GameConfig.h"
#include "Tension/Renderer/MeshLibrary.h"
#include "Tension/Renderer/RenderScene.h"
#include "Tension/Scene/SceneDocument.h"
#include "TensionTestPaths.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>

namespace
{

	std::filesystem::path WriteTriangle(const std::filesystem::path& directory)
	{
		std::filesystem::create_directories(directory);
		const float positions[] = {0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f};
		const std::uint16_t indices[] = {0, 1, 2};
		{
			std::ofstream bin(directory / "triangle.bin", std::ios::binary);
			bin.write(reinterpret_cast<const char*>(positions), sizeof(positions));
			bin.write(reinterpret_cast<const char*>(indices), sizeof(indices));
		}

		std::ofstream gltf(directory / "triangle.gltf");
		gltf << R"({
			"asset":{"version":"2.0"},
			"scenes":[{"nodes":[0]}],
			"nodes":[{"mesh":0}],
			"meshes":[{"name":"Triangle","primitives":[{"attributes":{"POSITION":0},"indices":1,"material":0}]}],
			"materials":[{"name":"Paint","pbrMetallicRoughness":{"baseColorFactor":[0.2,0.3,0.4,1],"metallicFactor":0.1,"roughnessFactor":0.9}}],
			"accessors":[
				{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"},
				{"bufferView":1,"componentType":5123,"count":3,"type":"SCALAR"}
			],
			"bufferViews":[
				{"buffer":0,"byteOffset":0,"byteLength":36},
				{"buffer":0,"byteOffset":36,"byteLength":6}
			],
			"buffers":[{"uri":"triangle.bin","byteLength":42}]
		})";
		return directory / "triangle.gltf";
	}

	void WriteRadiance(const std::filesystem::path& path, float red, float green, float blue)
	{
		const char header[] = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 1 +X 1\n";
		std::vector<std::uint8_t> bytes(header, header + sizeof(header) - 1);
		const float maxChannel = std::max(red, std::max(green, blue));
		int exponent = 0;
		const float scale = maxChannel > 0.0f ? std::frexp(maxChannel, &exponent) * 256.0f / maxChannel : 0.0f;
		bytes.push_back(static_cast<std::uint8_t>(red * scale));
		bytes.push_back(static_cast<std::uint8_t>(green * scale));
		bytes.push_back(static_cast<std::uint8_t>(blue * scale));
		bytes.push_back(static_cast<std::uint8_t>(maxChannel > 0.0f ? exponent + 128 : 0));
		std::ofstream file(path, std::ios::binary);
		file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
	}

	bool FileContains(const std::filesystem::path& path, std::string_view needle)
	{
		std::ifstream file(path, std::ios::binary);
		const std::string data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
		return data.find(needle) != std::string::npos;
	}

} // namespace

TEST_CASE("Editor session authors a scene, plays it, and restores it")
{
	const std::filesystem::path directory = std::filesystem::temp_directory_path() / "tension-editor-session";
	WriteTriangle(directory);
	std::filesystem::path scriptPath = directory / "move.lua";
	{
		std::ofstream script(scriptPath);
		script << "function OnUpdate(dt)\n"
				  "  local x, y, z = Tension.GetPosition(entity)\n"
				  "  Tension.SetPosition(entity, x + 1, y, z)\n"
				  "end\n";
	}

	Tension::Editor::EditorSession session;
	session.SetAssetRoot(directory);

	const Tension::Entity prefab = session.CreatePrefab("Crate");
	REQUIRE(prefab);
	CHECK(session.SetTranslation({0.0f, 8.0f, 0.0f}));
	CHECK(session.AddRigidBody(Tension::BodyType::Dynamic));

	const Tension::Entity drop = session.CreateEntity("Drop");
	REQUIRE(drop);
	CHECK(session.GetSelection() == drop);
	CHECK(session.SetTranslation({0.0f, 5.0f, 0.0f}));
	CHECK(session.AddRigidBody(Tension::BodyType::Dynamic));
	Tension::BoxColliderComponent box;
	box.HalfExtents = {0.5f, 0.5f, 0.5f};
	CHECK(session.SetBoxCollider(box));
	CHECK(session.SetMesh("triangle.gltf"));
	Tension::MaterialComponent material;
	material.Name = "Authored";
	material.BaseColorFactor = {0.9f, 0.1f, 0.2f, 1.0f};
	material.MetallicFactor = 0.0f;
	material.RoughnessFactor = 0.4f;
	CHECK(session.SetMaterial(material));

	const Tension::Editor::CommandResult scriptCommand =
		Tension::Editor::ExecuteCommands(session, "set-script-file move.lua\n", directory);
	CHECK(scriptCommand.Ok);

	CHECK_FALSE(session.SetMesh("missing.gltf"));
	CHECK(session.GetScene().TryGetComponent<Tension::MeshComponent>(drop)->AssetPath == "triangle.gltf");

	std::string worldError;
	const Tension::RenderScene world = session.BuildRenderScene(worldError);
	CHECK(worldError.empty());
	REQUIRE(world.Items.size() == 1);
	CHECK(world.Items[0].Geometry != nullptr);
	CHECK(world.Items[0].HasOverride);
	CHECK(world.Items[0].Override.BaseColor.x == doctest::Approx(0.9f));
	CHECK(world.Items[0].Override.Roughness == doctest::Approx(0.4f));
	CHECK(world.Items[0].Transform[3].y == doctest::Approx(5.0f));
	CHECK(world.Items[0].Selected);
	CHECK(world.ShowGrid);

	CHECK(session.SetTranslation({3.0f, 5.0f, 0.0f}));
	CHECK(session.GetScene().GetTranslation(drop).x == doctest::Approx(3.0f));

	const std::filesystem::path scenePath = directory / "authored.tscene";
	CHECK(session.Save(scenePath));

	CHECK(session.EnterPlay());
	CHECK_FALSE(session.SetTranslation({9.0f, 9.0f, 9.0f}));
	CHECK(session.GetLastError() == "The editor is in play");
	for (int step = 0; step < 30; ++step)
		CHECK(session.StepPlay(Tension::Scene::PhysicsStepSeconds));

	CHECK(session.GetScene().GetTranslation(drop).x == doctest::Approx(32.0f).epsilon(0.05f));
	CHECK(session.GetScene().GetTranslation(drop).y < 4.0f);
	CHECK(session.GetScene().GetTranslation(prefab).y == doctest::Approx(8.0f));

	CHECK(session.StopPlay());
	CHECK(session.GetSelection() == session.GetScene().FindEntity("Drop"));
	CHECK(session.GetScene().GetTranslation(session.GetSelection()).x == doctest::Approx(3.0f).epsilon(1.0e-3));
	CHECK(session.GetScene().GetTranslation(session.GetSelection()).y == doctest::Approx(5.0f).epsilon(1.0e-3));

	Tension::Editor::EditorSession reloaded;
	CHECK(reloaded.Load(scenePath));
	const Tension::Entity loaded = reloaded.GetScene().FindEntity("Drop");
	REQUIRE(loaded);
	CHECK(reloaded.GetScene().TryGetComponent<Tension::MeshComponent>(loaded)->AssetPath == "triangle.gltf");
	CHECK(reloaded.GetScene().TryGetComponent<Tension::MaterialComponent>(loaded)->Name == "Authored");
	CHECK(reloaded.GetScene().HasComponent<Tension::ScriptComponent>(loaded));
	CHECK(reloaded.GetScene().FindPrefab("Crate"));

	std::ofstream runtime(directory / "TensionRuntime", std::ios::binary);
	runtime << "runtime";
	runtime.close();
	std::filesystem::permissions(directory / "TensionRuntime", std::filesystem::perms::owner_read |
																   std::filesystem::perms::owner_write |
																   std::filesystem::perms::owner_exec);

	const std::filesystem::path exported = directory / "export";
	Tension::GameConfig config;
	config.Title = "Drop Game";
	CHECK(session.ExportRuntime(exported, directory / "TensionRuntime", config));
	CHECK(std::filesystem::is_regular_file(exported / "Drop Game"));
	CHECK(std::filesystem::is_regular_file(exported / "game.cfg"));
	CHECK(std::filesystem::is_regular_file(exported / "data" / "authored.tscene"));
	CHECK(std::filesystem::is_regular_file(exported / "data" / "triangle.gltf"));
	CHECK(std::filesystem::is_regular_file(exported / "data" / "triangle.bin"));
	CHECK(std::filesystem::is_regular_file(exported / "data" / "move.lua"));
	// The export folder sits inside the project and is not copied into itself.
	CHECK_FALSE(std::filesystem::exists(exported / "data" / "export"));

	Tension::MeshLibrary library;
	std::string importError;
	CHECK(library.Load(exported / "data" / "triangle.gltf", importError) != nullptr);

	Tension::Scene played;
	const Tension::SceneDocumentResult game =
		Tension::SceneDocument::Load(played, exported / "data" / "authored.tscene");
	REQUIRE(game.Ok);
	const Tension::Entity exportedDrop = played.FindEntity("Drop");
	REQUIRE(exportedDrop);
	CHECK(played.TryGetComponent<Tension::MeshComponent>(exportedDrop)->AssetPath == "triangle.gltf");
	played.OnUpdate(Tension::Timestep(Tension::Scene::PhysicsStepSeconds));
	played.OnUpdate(Tension::Timestep(Tension::Scene::PhysicsStepSeconds));
	CHECK(played.GetTranslation(exportedDrop).y < 5.0f);
	CHECK(played.GetTranslation(exportedDrop).x > 3.0f);
}

TEST_CASE("Editor commands drive selection, queries, and play")
{
	Tension::Editor::EditorSession session;
	const char* commands = R"(
		# author two crates and move the second
		create First
		set-position 0 0 0
		create "Second Crate"
		set-position 0 1 0
		select First
		get-tag
		select "Second Crate"
		set-position 3 1 0
		get-position
		list
		play
		set-position 4 4 4
	)";

	const Tension::Editor::CommandResult result = Tension::Editor::ExecuteCommands(session, commands, {});
	CHECK_FALSE(result.Ok);
	CHECK(result.Error == "The editor is in play");
	bool sawTag = false;
	bool sawMove = false;
	bool sawList = false;
	for (const std::string& line : result.Output)
	{
		if (line == "ok \"First\"")
			sawTag = true;
		if (line == "ok 3 1 0")
			sawMove = true;
		if (line == "ok \"First\" \"Second Crate\"")
			sawList = true;
	}
	CHECK(sawTag);
	CHECK(sawMove);
	CHECK(sawList);
	CHECK(session.IsPlaying());
	CHECK(session.StopPlay());
}

TEST_CASE("Editor commands author lights, materials, settings, and the camera")
{
	const std::filesystem::path directory = std::filesystem::temp_directory_path() / "tension-command-authoring";
	std::filesystem::remove_all(directory);
	std::filesystem::create_directories(directory);
	{
		std::ofstream script(directory / "spin.lua", std::ios::binary);
		script << "function OnUpdate(dt) end\n";
	}

	Tension::Editor::EditorSession session;
	session.SetAssetRoot(directory);
	const char* commands = R"(
		create-point-light
		set-point-light 1 0.5 0 25 9
		create-spot-light
		set-spot-light 0 0 1 50 12 15 30
		create-light
		set-light 1 1 0.9 4 0
		create-camera
		set-camera 75 0.2 300 1
		create-shape cube
		set-unlit 1
		set-script-file spin.lua
		remove-component Material
		create-shape sphere
		set-material Shiny 1 1 1 1 1 0.1
		setting tonemap agx
		setting background 0.1 0.2 0.3
		setting shadows 0
		viewport-size 320 240
		look-from 0 0 10 0 0 0
		frame
		reload-scripts
		dump
	)";
	const Tension::Editor::CommandResult result = Tension::Editor::ExecuteCommands(session, commands, directory);
	INFO(result.Error);
	REQUIRE(result.Ok);
	CHECK(result.Output.back().find("point-light 1 0.5 0 25 9") != std::string::npos);
	CHECK(result.Output.back().find("script-name \"spin.lua\"") != std::string::npos);

	const Tension::Scene& scene = session.GetScene();
	const Tension::PointLightComponent* point =
		scene.TryGetComponent<Tension::PointLightComponent>(scene.FindEntity("Point Light"));
	REQUIRE(point != nullptr);
	CHECK(point->Range == doctest::Approx(9.0f));
	const Tension::SpotLightComponent* spot =
		scene.TryGetComponent<Tension::SpotLightComponent>(scene.FindEntity("Spot Light"));
	REQUIRE(spot != nullptr);
	CHECK(spot->InnerAngle == doctest::Approx(glm::radians(15.0f)));
	CHECK(spot->OuterAngle == doctest::Approx(glm::radians(30.0f)));
	CHECK_FALSE(scene.TryGetComponent<Tension::DirectionalLightComponent>(scene.FindEntity("Light"))->CastShadows);
	CHECK(scene.TryGetComponent<Tension::CameraComponent>(scene.FindEntity("Camera"))->FieldOfView ==
		  doctest::Approx(glm::radians(75.0f)));
	const Tension::Entity cube = scene.FindEntity("Cube");
	CHECK_FALSE(scene.HasComponent<Tension::MaterialComponent>(cube));
	CHECK(scene.TryGetComponent<Tension::ScriptComponent>(cube)->Name == "spin.lua");
	CHECK(scene.GetSettings().Tonemap == Tension::ToneMapping::AgX);
	CHECK(scene.GetSettings().BackgroundColor.z == doctest::Approx(0.3f));
	CHECK_FALSE(scene.GetSettings().Shadows);
	CHECK(session.GetViewport().GetWidth() == 320);

	// Editing the script file and reloading puts the new source in the scene.
	{
		std::ofstream script(directory / "spin.lua", std::ios::binary);
		script << "function OnUpdate(dt) Tension.Log('changed') end\n";
	}
	const Tension::Editor::CommandResult reload =
		Tension::Editor::ExecuteCommands(session, "reload-scripts\n", directory);
	REQUIRE(reload.Ok);
	CHECK(reload.Output.back() == "ok 1");
	CHECK(scene.TryGetComponent<Tension::ScriptComponent>(cube)->Source.find("changed") != std::string::npos);

	// Errors name the command.
	CHECK_FALSE(Tension::Editor::ExecuteCommands(session, "setting nonsense 1\n", directory).Ok);
	CHECK_FALSE(Tension::Editor::ExecuteCommands(session, "remove-component Wheels\n", directory).Ok);
	CHECK_FALSE(Tension::Editor::ExecuteCommands(session, "set-point-light 1 1 1 -5 2\n", directory).Ok);
	const Tension::Editor::CommandResult shot =
		Tension::Editor::ExecuteCommands(session, "screenshot out.png\n", directory);
	CHECK_FALSE(shot.Ok);
	CHECK(shot.Error.find("GPU") != std::string::npos);
}

TEST_CASE("Pick command selects the entity under a viewport pixel")
{
	Tension::Editor::EditorSession session;
	const char* commands = R"(
		create-shape cube
		viewport-size 200 200
		look-from 0 0 5 0 0 0
		pick 100 100
		pick 2 2
	)";
	const Tension::Editor::CommandResult result = Tension::Editor::ExecuteCommands(session, commands, {});
	INFO(result.Error);
	REQUIRE(result.Ok);
	CHECK(result.Output[3] == "ok Cube");
	CHECK(result.Output[4] == "ok none");
}

TEST_CASE("Editor layer runs a command file without a window")
{
	const std::filesystem::path directory = std::filesystem::temp_directory_path() / "tension-editor-layer";
	std::filesystem::create_directories(directory);
	const std::filesystem::path commands = directory / "author.commands";
	{
		std::ofstream file(commands);
		file << "create Crate\nset-position 1 2 3\nadd-rigidbody static\nset-box 0.5 0.5 0.5\n";
	}

	char arg0[] = "TensionEditor";
	char headless[] = "--headless";
	char frames[] = "--frames";
	char frameCount[] = "1";
	char commandFlag[] = "--commands";
	std::string commandPath = commands.string();
	std::vector<char> commandValue(commandPath.begin(), commandPath.end());
	commandValue.push_back('\0');
	char* argv[] = {arg0, headless, frames, frameCount, commandFlag, commandValue.data()};

	Tension::ApplicationSpec spec;
	spec.Name = "Editor Layer Test";
	spec.Headless = true;
	spec.MaxFrames = 1;
	spec.Argc = 6;
	spec.Argv = argv;

	Tension::Application application(spec);
	auto layer = std::make_unique<Tension::Editor::EditorLayer>();
	Tension::Editor::EditorLayer* editor = layer.get();
	application.PushLayer(std::move(layer));
	application.Run();

	CHECK(application.GetWindow() == nullptr);
	CHECK(application.GetExitCode() == 0);
	const Tension::Entity crate = editor->GetSession().GetScene().FindEntity("Crate");
	REQUIRE(crate);
	CHECK(editor->GetSession().GetScene().GetTranslation(crate).y == doctest::Approx(2.0f));
	CHECK(editor->GetSession().GetScene().GetBodyType(crate) == Tension::BodyType::Static);
	CHECK(editor->GetSession().GetScene().HasComponent<Tension::BoxColliderComponent>(crate));
	CHECK_FALSE(editor->GetSession().IsPlaying());
}

TEST_CASE("Editor undo restores a rename and a duplicate")
{
	const std::filesystem::path directory = std::filesystem::temp_directory_path() / "tension-editor-undo";
	WriteTriangle(directory);

	Tension::Editor::EditorSession session;
	session.SetAssetRoot(directory);
	const Tension::Entity entity = session.CreateEntity("Crate");
	REQUIRE(entity);
	CHECK(session.SetTranslation({1.0f, 2.0f, 3.0f}));
	CHECK(session.SetMesh("triangle.gltf"));
	CHECK(session.SetTag("Renamed"));
	CHECK(session.Undo());
	const Tension::Entity restored = session.GetSelection();
	REQUIRE(session.GetScene().IsAlive(restored));
	CHECK(session.GetScene().GetTag(restored) == "Crate");
	CHECK(session.GetScene().GetTranslation(restored).x == doctest::Approx(1.0f));
	CHECK(session.Redo());
	CHECK(session.GetScene().GetTag(session.GetSelection()) == "Renamed");

	const Tension::Entity source = session.GetSelection();
	const Tension::Entity copy = session.DuplicateSelection();
	REQUIRE(copy);
	CHECK(copy != source);
	CHECK(session.GetScene().GetTag(copy) == "Renamed Copy");
	CHECK(session.GetScene().GetTranslation(copy).x == doctest::Approx(1.5f));
	CHECK(session.GetScene().GetTranslation(copy).y == doctest::Approx(2.0f));
	const Tension::MeshComponent* mesh = session.GetScene().TryGetComponent<Tension::MeshComponent>(copy);
	REQUIRE(mesh != nullptr);
	CHECK(mesh->AssetPath == "triangle.gltf");
	CHECK(session.Undo());
	CHECK_FALSE(session.GetScene().IsAlive(copy));
	CHECK(session.GetScene().GetTag(session.GetSelection()) == "Renamed");
}

TEST_CASE("A coalesced edit is one undo step")
{
	Tension::Editor::EditorSession session;
	REQUIRE(session.CreateEntity("Crate"));
	session.BeginCoalesce();
	CHECK(session.SetTranslation({1.0f, 0.0f, 0.0f}));
	CHECK(session.SetTranslation({2.0f, 0.0f, 0.0f}));
	session.EndCoalesce();
	CHECK(session.GetScene().GetTranslation(session.GetSelection()).x == doctest::Approx(2.0f));
	CHECK(session.Undo());
	CHECK(session.GetScene().GetTranslation(session.GetSelection()).x == doctest::Approx(0.0f));
	CHECK(session.GetScene().GetEntityCount() == 1);
}

TEST_CASE("Placing a mesh or script is one undo step")
{
	const std::filesystem::path directory = std::filesystem::temp_directory_path() / "tension-place-asset";
	WriteTriangle(directory);
	{
		std::ofstream script(directory / "move.lua");
		script << "function OnUpdate(dt)\nend\n";
	}

	Tension::Editor::EditorSession session;
	session.SetAssetRoot(directory);
	const Tension::Entity placed = session.PlaceMesh(directory / "triangle.gltf");
	REQUIRE(placed);
	CHECK(session.GetSelection() == placed);
	const Tension::MeshComponent* mesh = session.GetScene().TryGetComponent<Tension::MeshComponent>(placed);
	REQUIRE(mesh != nullptr);
	CHECK(mesh->AssetPath == "triangle.gltf");
	CHECK(session.GetScene().GetTranslation(placed) == session.GetViewport().GetPivot());
	CHECK(session.Undo());
	CHECK(session.GetScene().GetEntityCount() == 0);

	const Tension::Editor::CommandResult command =
		Tension::Editor::ExecuteCommands(session, "place-mesh triangle.gltf\nplace-script move.lua\n", directory);
	CHECK(command.Ok);
	const Tension::Entity meshEntity = session.GetScene().FindEntity("triangle");
	const Tension::Entity scriptEntity = session.GetScene().FindEntity("move");
	REQUIRE(meshEntity);
	REQUIRE(scriptEntity);
	const Tension::ScriptComponent* script = session.GetScene().TryGetComponent<Tension::ScriptComponent>(scriptEntity);
	REQUIRE(script != nullptr);
	CHECK(script->Name == "move.lua");
	CHECK(script->Source.find("OnUpdate") != std::string::npos);
	CHECK(session.Undo());
	CHECK_FALSE(session.GetScene().FindEntity("move"));
	CHECK(session.GetScene().FindEntity("triangle"));
	CHECK(session.Undo());
	CHECK(session.GetScene().GetEntityCount() == 0);
}

TEST_CASE("Editor rotation and scale keep children and undo together")
{
	Tension::Editor::EditorSession session;
	const Tension::Entity root = session.CreateEntity("Root");
	REQUIRE(root);
	CHECK(session.SetTranslation({0.0f, 0.0f, 0.0f}));
	const Tension::Entity child = session.CreateEntity("Child");
	REQUIRE(child);
	CHECK(session.SetTranslation({2.0f, 0.0f, 0.0f}));
	CHECK(session.Select(root));
	CHECK(session.SetParent(child, root));
	CHECK(session.SetRotationEuler({0.0f, Tension::Pi * 0.5f, 0.0f}));
	const Tension::TransformComponent* rotated = session.GetScene().TryGetComponent<Tension::TransformComponent>(root);
	REQUIRE(rotated != nullptr);
	const Tension::Vector3 expected = rotated->Rotation * Tension::Vector3(2.0f, 0.0f, 0.0f);
	CHECK(glm::length(session.GetScene().GetTranslation(child) - expected) < 0.05f);
	CHECK(glm::length(session.GetScene().GetTranslation(child) - Tension::Vector3(2.0f, 0.0f, 0.0f)) > 0.5f);
	CHECK(session.Undo());
	const Tension::Entity restoredChild = session.GetScene().FindEntity("Child");
	REQUIRE(restoredChild);
	CHECK(session.GetScene().GetTranslation(restoredChild).x == doctest::Approx(2.0f).epsilon(1.0e-3));

	CHECK(session.Select(session.GetScene().FindEntity("Root")));
	CHECK(session.SetScale({2.0f, 1.0f, 1.0f}));
	CHECK(session.GetScene().GetTranslation(session.GetScene().FindEntity("Child")).x ==
		  doctest::Approx(4.0f).epsilon(1.0e-3));
	CHECK(session.GetScene().GetScale(session.GetScene().FindEntity("Child")).x ==
		  doctest::Approx(2.0f).epsilon(1.0e-3));
	CHECK(session.Undo());
	CHECK(session.GetScene().GetTranslation(session.GetScene().FindEntity("Child")).x ==
		  doctest::Approx(2.0f).epsilon(1.0e-3));
}

TEST_CASE("Viewport picking selects the shape under the pointer")
{
	Tension::Editor::EditorSession session;
	const Tension::Entity floor = session.CreateShape(Tension::PrimitiveShape::Plane);
	const Tension::Entity box = session.CreateShape(Tension::PrimitiveShape::Cube);
	REQUIRE(floor);
	REQUIRE(box);
	CHECK(session.SetTranslation({0.0f, 0.5f, 0.0f}));
	session.SetViewportSize(320, 240);
	session.GetViewport().ClearSelection();

	float x = 0.0f;
	float y = 0.0f;
	REQUIRE(session.GetViewport().GetCamera().WorldToScreen(Tension::Vector3(0.0f, 0.5f, 0.0f), 320.0f, 240.0f, x, y));
	CHECK(session.PickAt(x, y));
	CHECK(session.GetSelection() == box);

	// The floor plane is picked where the box is not.
	REQUIRE(session.GetViewport().GetCamera().WorldToScreen(Tension::Vector3(1.5f, 0.0f, 1.5f), 320.0f, 240.0f, x, y));
	CHECK(session.PickAt(x, y));
	CHECK(session.GetSelection() == floor);

	// The sky picks nothing and clears the selection.
	CHECK_FALSE(session.PickAt(160.0f, 1.0f));
	CHECK_FALSE(session.GetSelection().IsValid());
}

TEST_CASE("Shape size keeps the matching collider")
{
	Tension::Editor::EditorSession session;
	const Tension::Entity box = session.CreateShape(Tension::PrimitiveShape::Cube);
	REQUIRE(box);
	CHECK(session.SetFriction(0.2f));
	Tension::PrimitiveComponent primitive;
	primitive.Shape = Tension::PrimitiveShape::Cube;
	primitive.Size = {2.0f, 4.0f, 6.0f};
	CHECK(session.SetPrimitive(primitive));
	const Tension::BoxColliderComponent* collider =
		session.GetScene().TryGetComponent<Tension::BoxColliderComponent>(box);
	REQUIRE(collider != nullptr);
	CHECK(collider->HalfExtents.x == doctest::Approx(1.0f));
	CHECK(collider->HalfExtents.y == doctest::Approx(2.0f));
	CHECK(collider->HalfExtents.z == doctest::Approx(3.0f));
	CHECK(collider->Friction == doctest::Approx(0.2f));

	CHECK(session.RemoveColliders());
	primitive.Size = {3.0f, 3.0f, 3.0f};
	CHECK(session.SetPrimitive(primitive));
	CHECK_FALSE(session.GetScene().HasComponent<Tension::BoxColliderComponent>(box));

	const Tension::Entity sphere = session.CreateShape(Tension::PrimitiveShape::Sphere);
	REQUIRE(sphere);
	primitive.Shape = Tension::PrimitiveShape::Sphere;
	primitive.Size = {3.0f, 1.0f, 1.0f};
	CHECK(session.SetPrimitive(primitive));
	const Tension::SphereColliderComponent* round =
		session.GetScene().TryGetComponent<Tension::SphereColliderComponent>(sphere);
	REQUIRE(round != nullptr);
	CHECK(round->Radius == doctest::Approx(1.5f));
}

TEST_CASE("A shaped scene can be edited, saved, and played")
{
	Tension::Editor::EditorSession session;
	REQUIRE(session.CreateShape(Tension::PrimitiveShape::Plane));
	const Tension::Entity box = session.CreateShape(Tension::PrimitiveShape::Cube);
	REQUIRE(box);
	CHECK(session.SetTranslation({0.0f, 3.0f, 0.0f}));
	CHECK(session.Undo());
	CHECK(session.GetScene().GetTranslation(session.GetScene().FindEntity("Cube")).y == doctest::Approx(0.0f));
	CHECK(session.Redo());
	const Tension::Entity raised = session.GetScene().FindEntity("Cube");
	REQUIRE(raised);
	CHECK(session.GetScene().GetTranslation(raised).y == doctest::Approx(3.0f));
	CHECK(session.Select(raised));
	CHECK(session.AddRigidBody(Tension::BodyType::Dynamic));

	const std::filesystem::path path =
		std::filesystem::temp_directory_path() / "tension-playable-scene" / "drop.tscene";
	std::filesystem::create_directories(path.parent_path());
	CHECK(session.Save(path));

	Tension::Editor::EditorSession loaded;
	CHECK(loaded.Load(path));
	const Tension::Entity drop = loaded.GetScene().FindEntity("Cube");
	const Tension::Entity floor = loaded.GetScene().FindEntity("Plane");
	REQUIRE(drop);
	REQUIRE(floor);
	const Tension::RigidBodyComponent* body = loaded.GetScene().TryGetComponent<Tension::RigidBodyComponent>(drop);
	REQUIRE(body != nullptr);
	CHECK(body->Type == Tension::BodyType::Dynamic);
	CHECK(loaded.GetScene().GetTranslation(drop).y == doctest::Approx(3.0f));

	CHECK(loaded.EnterPlay());
	bool played = true;
	for (int step = 0; step < 180; ++step)
		played = loaded.StepPlay(1.0f / 60.0f) && played;
	CHECK(played);
	const float rested = loaded.GetScene().GetTranslation(drop).y;
	CHECK(rested < 2.0f);
	CHECK(rested > 0.3f);
	CHECK(rested < 1.4f);
	CHECK(loaded.StopPlay());
	CHECK(loaded.GetScene().GetTranslation(loaded.GetScene().FindEntity("Cube")).y == doctest::Approx(3.0f));
}

TEST_CASE("Material, mesh, and script edits undo as one step")
{
	const std::filesystem::path directory = std::filesystem::temp_directory_path() / "tension-assign-asset";
	WriteTriangle(directory);
	{
		std::ofstream script(directory / "move.lua");
		script << "function OnUpdate(dt)\nend\n";
	}

	Tension::Editor::EditorSession session;
	session.SetAssetRoot(directory);
	REQUIRE(session.CreateEntity("Prop"));

	session.BeginCoalesce();
	Tension::MaterialComponent red;
	red.BaseColorFactor = {1.0f, 0.0f, 0.0f, 1.0f};
	red.MetallicFactor = 0.0f;
	red.RoughnessFactor = 1.0f;
	CHECK(session.SetMaterial(red));
	Tension::MaterialComponent green = red;
	green.BaseColorFactor = {0.0f, 1.0f, 0.0f, 1.0f};
	CHECK(session.SetMaterial(green));
	session.EndCoalesce();
	CHECK(session.GetScene()
			  .TryGetComponent<Tension::MaterialComponent>(session.GetScene().FindEntity("Prop"))
			  ->BaseColorFactor.g == doctest::Approx(1.0f));
	CHECK(session.Undo());
	CHECK_FALSE(session.GetScene().HasComponent<Tension::MaterialComponent>(session.GetScene().FindEntity("Prop")));

	CHECK(session.Select(session.GetScene().FindEntity("Prop")));
	CHECK(session.SetMesh("triangle.gltf"));
	CHECK(session.Undo());
	CHECK_FALSE(session.GetScene().HasComponent<Tension::MeshComponent>(session.GetScene().FindEntity("Prop")));

	CHECK(session.Select(session.GetScene().FindEntity("Prop")));
	CHECK(session.AssignAsset(directory / "triangle.gltf"));
	CHECK(
		session.GetScene().TryGetComponent<Tension::MeshComponent>(session.GetScene().FindEntity("Prop"))->AssetPath ==
		"triangle.gltf");
	CHECK(session.AssignAsset(directory / "triangle.gltf"));
	CHECK(session.Undo());
	CHECK_FALSE(session.GetScene().HasComponent<Tension::MeshComponent>(session.GetScene().FindEntity("Prop")));

	CHECK(session.Select(session.GetScene().FindEntity("Prop")));
	CHECK(session.SetScript("function OnUpdate(dt)\nend\n", std::string("Move")));
	const Tension::ScriptComponent* script =
		session.GetScene().TryGetComponent<Tension::ScriptComponent>(session.GetScene().FindEntity("Prop"));
	REQUIRE(script != nullptr);
	CHECK(script->Name == "Move");
	CHECK(script->Source.find("OnUpdate") != std::string::npos);
	CHECK(session.Undo());
	CHECK_FALSE(session.GetScene().HasComponent<Tension::ScriptComponent>(session.GetScene().FindEntity("Prop")));

	const Tension::Editor::CommandResult assigned =
		Tension::Editor::ExecuteCommands(session, "select Prop\nassign move.lua\n", directory);
	CHECK(assigned.Ok);
	script = session.GetScene().TryGetComponent<Tension::ScriptComponent>(session.GetScene().FindEntity("Prop"));
	REQUIRE(script != nullptr);
	CHECK(script->Name == "move.lua");
	CHECK(session.Undo());
	CHECK_FALSE(session.GetScene().HasComponent<Tension::ScriptComponent>(session.GetScene().FindEntity("Prop")));
}

TEST_CASE("Rotating and scaling a parent carries its child and undoes as one step")
{
	Tension::Editor::EditorSession session;
	const Tension::Entity box = session.CreateShape(Tension::PrimitiveShape::Cube);
	REQUIRE(box);
	const Tension::Entity child = session.CreateEntity("Child");
	REQUIRE(child);
	CHECK(session.SetTranslation({2.0f, 0.0f, 0.0f}));
	CHECK(session.Select(box));
	CHECK(session.SetParent(child, box));

	// A gizmo drag arrives as many small edits. Coalescing makes them one undo step.
	session.BeginCoalesce();
	CHECK(session.SetRotationEuler(Tension::Vector3(0.0f, glm::radians(45.0f), 0.0f)));
	CHECK(session.SetRotationEuler(Tension::Vector3(0.0f, glm::radians(90.0f), 0.0f)));
	session.EndCoalesce();
	const Tension::Vector3 rotated = session.GetScene().GetTranslation(child);
	CHECK(rotated.z == doctest::Approx(-2.0f).epsilon(0.01));
	CHECK(session.Undo());
	CHECK(session.GetScene().GetTranslation(session.GetScene().FindEntity("Child")).x ==
		  doctest::Approx(2.0f).epsilon(0.01));
	CHECK(session.Redo());
	CHECK(glm::length(session.GetScene().GetTranslation(session.GetScene().FindEntity("Child")) - rotated) < 0.01f);

	CHECK(session.Undo());
	CHECK(session.Select(session.GetScene().FindEntity("Cube")));
	CHECK(session.SetScale(Tension::Vector3(2.0f, 1.0f, 1.0f)));
	CHECK(session.GetScene().GetTranslation(session.GetScene().FindEntity("Child")).x == doctest::Approx(4.0f));
	CHECK(session.Undo());
	CHECK(session.GetScene().GetScale(session.GetScene().FindEntity("Cube")).x == doctest::Approx(1.0f));
	CHECK(session.GetScene().GetTranslation(session.GetScene().FindEntity("Child")).x == doctest::Approx(2.0f));
}

TEST_CASE("Play shows the scene camera and the authored light")
{
	Tension::Editor::EditorSession session;
	const Tension::Entity cameraEntity = session.CreateCamera();
	REQUIRE(cameraEntity);
	CHECK(session.SetTranslation({4.0f, 1.0f, 0.0f}));
	std::string error;
	const Tension::RenderScene editing = session.BuildRenderScene(error);
	CHECK(error.empty());
	CHECK(editing.Camera.Position.x != doctest::Approx(4.0f));
	CHECK_FALSE(editing.HasSun);

	CHECK(session.EnterPlay());
	const Tension::RenderScene playing = session.BuildRenderScene(error);
	CHECK(playing.Camera.Position.x == doctest::Approx(4.0f));
	CHECK(playing.Camera.Position.y == doctest::Approx(1.0f));
	CHECK_FALSE(playing.ShowGrid);
	CHECK(session.StopPlay());
	const Tension::RenderScene stopped = session.BuildRenderScene(error);
	CHECK(stopped.Camera.Position.x != doctest::Approx(4.0f));

	CHECK(session.Select(session.GetScene().FindEntity("Camera")));
	const Tension::Entity light = session.CreateLight();
	REQUIRE(light);
	Tension::DirectionalLightComponent dim;
	dim.Color = {0.1f, 0.2f, 0.3f};
	dim.Intensity = 2.0f;
	dim.CastShadows = false;
	CHECK(session.SetLight(dim));
	const Tension::RenderScene lit = session.BuildRenderScene(error);
	CHECK(lit.HasSun);
	CHECK(lit.Sun.Color.z == doctest::Approx(0.3f));
	CHECK(lit.Sun.Intensity == doctest::Approx(2.0f));
	CHECK_FALSE(lit.Sun.CastShadows);
	CHECK(glm::length(lit.Sun.Direction - glm::normalize(Tension::Vector3(-0.3f, -1.0f, -0.2f))) < 0.05f);
	CHECK(session.Undo());
	const Tension::RenderScene restored = session.BuildRenderScene(error);
	CHECK(restored.Sun.Intensity == doctest::Approx(Tension::DirectionalLightComponent{}.Intensity));
	CHECK(restored.Sun.CastShadows);
}

TEST_CASE("Importing a glTF copies the mesh and its buffer")
{
	const std::filesystem::path source = std::filesystem::temp_directory_path() / "tension-import-source";
	const std::filesystem::path project = std::filesystem::temp_directory_path() / "tension-import-project";
	std::filesystem::remove_all(source);
	std::filesystem::remove_all(project);
	WriteTriangle(source);
	std::filesystem::create_directories(project);

	Tension::Editor::EditorSession session;
	session.SetAssetRoot(project);
	const std::string stored = session.ImportMesh(source / "triangle.gltf");
	CHECK(stored == "triangle.gltf");
	CHECK(std::filesystem::is_regular_file(project / "triangle.gltf"));
	CHECK(std::filesystem::is_regular_file(project / "triangle.bin"));

	const Tension::Entity placed = session.PlaceMesh(stored);
	REQUIRE(placed);
	const Tension::MeshComponent* mesh = session.GetScene().TryGetComponent<Tension::MeshComponent>(placed);
	REQUIRE(mesh != nullptr);
	CHECK(mesh->AssetPath == "triangle.gltf");

	std::string error;
	const Tension::RenderScene world = session.BuildRenderScene(error);
	CHECK(error.empty());
	CHECK(world.Items.size() == 1);
}

TEST_CASE("Scene settings reach the render scene, save, and undo")
{
	const std::filesystem::path directory = std::filesystem::temp_directory_path() / "tension-editor-lighting";
	std::filesystem::remove_all(directory);
	std::filesystem::create_directories(directory);
	WriteRadiance(directory / "studio.hdr", 0.2f, 0.8f, 0.4f);

	Tension::Editor::EditorSession session;
	session.SetAssetRoot(directory);
	std::string error;
	const Tension::RenderScene procedural = session.BuildRenderScene(error);
	CHECK(error.empty());
	CHECK(procedural.Environment.Hdri == nullptr);
	CHECK(procedural.Post.Tonemap == Tension::Tonemapper::Aces);
	CHECK(procedural.Post.Exposure == doctest::Approx(1.0f));
	CHECK(procedural.Post.AmbientOcclusion);
	CHECK(procedural.Post.Bloom);

	CHECK(session.SetEnvironment("studio.hdr"));
	CHECK(session.SetExposure(2.5f));
	Tension::SceneSettings settings = session.GetScene().GetSettings();
	settings.Tonemap = Tension::ToneMapping::AgX;
	settings.Bloom = false;
	settings.ShadowDistance = 30.0f;
	CHECK(session.SetSettings(settings));
	REQUIRE(session.CreateShape(Tension::PrimitiveShape::Cube));
	const Tension::RenderScene lit = session.BuildRenderScene(error);
	CHECK(error.empty());
	REQUIRE(lit.Environment.Hdri != nullptr);
	CHECK(lit.Environment.Hdri->Pixels.Width() > 0);
	CHECK(lit.Environment.Hdri->Pixels.LoadRgb32(0, 0).y == doctest::Approx(0.8f).epsilon(0.02));
	CHECK(lit.Post.Exposure == doctest::Approx(2.5f));
	CHECK(lit.Post.Tonemap == Tension::Tonemapper::AgX);
	CHECK_FALSE(lit.Post.Bloom);
	CHECK(lit.Shadows.MaxDistance == doctest::Approx(30.0f));

	const Tension::RenderScene again = session.BuildRenderScene(error);
	CHECK(again.Environment.Hdri == lit.Environment.Hdri);

	const std::filesystem::path scenePath = directory / "lit.tscene";
	CHECK(session.Save(scenePath));
	Tension::Editor::EditorSession loaded;
	CHECK(loaded.Load(scenePath));
	CHECK(loaded.GetScene().GetSettings().Environment == "studio.hdr");
	CHECK(loaded.GetScene().GetSettings().Exposure == doctest::Approx(2.5f));
	CHECK(loaded.GetScene().GetSettings().Tonemap == Tension::ToneMapping::AgX);
	CHECK_FALSE(loaded.GetScene().GetSettings().Bloom);

	CHECK(session.Undo());
	CHECK_FALSE(session.GetScene().FindEntity("Cube"));
	CHECK(session.Undo());
	CHECK(session.GetScene().GetSettings().Bloom);
	CHECK(session.GetScene().GetSettings().Exposure == doctest::Approx(2.5f));
	CHECK(session.Undo());
	CHECK(session.GetScene().GetSettings().Exposure == doctest::Approx(1.0f));
	CHECK(session.GetScene().GetSettings().Environment == "studio.hdr");
	CHECK(session.Undo());
	CHECK(session.GetScene().GetSettings().Environment.empty());
	CHECK_FALSE(session.SetEnvironment("missing.hdr"));

	settings = session.GetScene().GetSettings();
	settings.Exposure = -1.0f;
	CHECK_FALSE(session.SetSettings(settings));
}

TEST_CASE("Editor console records a device error")
{
	Tension::Editor::EditorConsole console;
	console.Push(Tension::LogLevel::Error, "Vulkan device creation failed");
	REQUIRE(console.Entries().size() == 1);
	CHECK(console.Entries()[0].Text == "Vulkan device creation failed");
	CHECK(console.Entries()[0].Level == Tension::LogLevel::Error);
	CHECK(console.Count(Tension::LogLevel::Error) == 1);

	// A repeated message is counted on one line.
	console.Push(Tension::LogLevel::Error, "Vulkan device creation failed");
	REQUIRE(console.Entries().size() == 1);
	CHECK(console.Entries()[0].Count == 2);
	CHECK(console.Count(Tension::LogLevel::Error) == 2);

	console.Push(Tension::LogLevel::Warn, "Mesh is missing");
	CHECK(console.Entries().size() == 2);
	console.Clear();
	CHECK(console.Entries().empty());
	CHECK(console.Count(Tension::LogLevel::Error) == 0);
}

TEST_CASE("Runtime executable has no editor command surface")
{
	CHECK(FileContains(TENSION_EDITOR_EXECUTABLE, "set-point-light"));
	CHECK_FALSE(FileContains(TENSION_RUNTIME_EXECUTABLE, "set-point-light"));
	CHECK_FALSE(FileContains(TENSION_RUNTIME_EXECUTABLE, "create-prefab"));
}
