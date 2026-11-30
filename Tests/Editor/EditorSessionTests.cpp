#include <doctest/doctest.h>

#include "EditorCommands.h"
#include "EditorConsole.h"
#include "EditorLayer.h"
#include "EditorSession.h"

#include "Tension/Core/Application.h"
#include "Tension/Platform/GraphicsDevice.h"
#include "Tension/Renderer/MeshLibrary.h"
#include "Tension/Renderer/Renderer.h"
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
	Tension::RenderWorld world = session.BuildRenderWorld(worldError);
	CHECK(worldError.empty());
	REQUIRE(world.Instances.size() == 1);
	CHECK(world.Instances[0].Geometry != nullptr);
	CHECK(world.Instances[0].Geometry->Materials[0].Name == "Authored");
	CHECK(world.Instances[0].Geometry->Materials[0].BaseColorFactor.x == doctest::Approx(0.9f));
	CHECK(world.Instances[0].Transform[3].y == doctest::Approx(5.0f));

	const std::unique_ptr<Tension::GraphicsDevice> device =
		Tension::GraphicsDevice::Create(Tension::GraphicsApi::Vulkan);
	REQUIRE(device != nullptr);
	CHECK_FALSE(device->IsAcquired());
	Tension::Renderer renderer(*device);
	const Tension::RenderSubmission submission = renderer.Draw(world);
	CHECK(submission.Gpu == Tension::GpuSubmitStatus::NotAcquired);
	CHECK(submission.Error.empty());
	REQUIRE(submission.Frame.has_value());
	CHECK(submission.Frame->PrimitiveCount == 1);

	const Tension::GizmoRay start{Tension::Vector3(0.4f, 6.0f, 0.0f), Tension::Vector3(0.0f, -1.0f, 0.0f)};
	const Tension::GizmoRay current{Tension::Vector3(3.4f, 6.0f, 0.0f), Tension::Vector3(0.0f, -1.0f, 0.0f)};
	const std::optional<Tension::GizmoHit> hit = session.PickTranslate(start);
	REQUIRE(hit.has_value());
	CHECK(hit->Axis == Tension::GizmoAxis::X);
	CHECK(session.TranslateSelection(start, current));
	CHECK(session.GetScene().GetTranslation(drop).x == doctest::Approx(3.0f).epsilon(1.0e-4));
	CHECK(session.GetScene().GetTranslation(drop).y == doctest::Approx(5.0f).epsilon(1.0e-4));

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
	CHECK(session.ExportRuntime(exported, directory / "TensionRuntime"));
	CHECK(std::filesystem::is_regular_file(exported / "TensionRuntime"));
	CHECK(std::filesystem::is_regular_file(exported / "game.tscene"));
	CHECK(std::filesystem::is_regular_file(exported / "assets" / "triangle.gltf"));
	CHECK(std::filesystem::is_regular_file(exported / "assets" / "triangle.bin"));

	Tension::MeshLibrary library;
	std::string importError;
	CHECK(library.Load(exported / "assets" / "triangle.gltf", importError) != nullptr);

	Tension::Scene played;
	const Tension::SceneDocumentResult game = Tension::SceneDocument::Load(played, exported / "game.tscene");
	REQUIRE(game.Ok);
	const Tension::Entity exportedDrop = played.FindEntity("Drop");
	REQUIRE(exportedDrop);
	CHECK(played.TryGetComponent<Tension::MeshComponent>(exportedDrop)->AssetPath == "assets/triangle.gltf");
	played.OnUpdate(Tension::Timestep(Tension::Scene::PhysicsStepSeconds));
	played.OnUpdate(Tension::Timestep(Tension::Scene::PhysicsStepSeconds));
	CHECK(played.GetTranslation(exportedDrop).y < 5.0f);
	CHECK(played.GetTranslation(exportedDrop).x > 3.0f);
}

TEST_CASE("Editor commands drive selection, queries, and the translate gizmo")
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
		pick-gizmo 0.4 2 0 0 -1 0
		translate 0.4 2 0 0 -1 0 3.4 2 0 0 -1 0
		get-position
		play
		set-position 4 4 4
	)";

	const Tension::Editor::CommandResult result = Tension::Editor::ExecuteCommands(session, commands, {});
	CHECK_FALSE(result.Ok);
	CHECK(result.Error == "The editor is in play");
	bool sawTag = false;
	bool sawMove = false;
	for (const std::string& line : result.Output)
	{
		if (line == "ok \"First\"")
			sawTag = true;
		if (line == "ok 3 1 0")
			sawMove = true;
	}
	CHECK(sawTag);
	CHECK(sawMove);
	CHECK(session.IsPlaying());
	CHECK(session.GetScene().GetTranslation(session.GetScene().FindEntity("Second Crate")).x ==
		  doctest::Approx(3.0f).epsilon(1.0e-3));
	CHECK(session.StopPlay());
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
	CHECK(script->Name == "move");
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

TEST_CASE("Viewport selection hits the shape, not the placeholder")
{
	Tension::Editor::EditorSession session;
	const Tension::Entity floor = session.CreateShape(Tension::PrimitiveShape::Plane);
	const Tension::Entity box = session.CreateShape(Tension::PrimitiveShape::Cube);
	REQUIRE(floor);
	REQUIRE(box);
	session.SetViewportSize(320, 240);
	session.GetViewport().ClearSelection();

	float x = 0.0f;
	float y = 0.0f;
	REQUIRE(session.GetViewport().GetCamera().WorldToScreen(Tension::Vector3(0.4f, 0.4f, 0.5f), 320.0f, 240.0f, x, y));
	Tension::Editor::ViewportPointer press;
	press.X = x;
	press.Y = y;
	press.LeftDown = true;
	press.LeftPressed = true;
	const Tension::Editor::ViewportAction picked = session.ApplyViewportPointer(press);
	CHECK(picked.SelectionChanged);
	CHECK(session.GetSelection() == box);

	session.ApplyViewportPointer({});
	const float length = session.GetViewport().GizmoLength(session.GetScene());
	const Tension::Vector3 axisPoint(0.0f, length * 0.75f, 0.0f);
	const Tension::Vector3 draggedPoint(0.0f, length * 0.75f + 2.0f, 0.0f);
	REQUIRE(session.GetViewport().GetCamera().WorldToScreen(axisPoint, 320.0f, 240.0f, x, y));
	press.X = x;
	press.Y = y;
	session.ApplyViewportPointer(press);
	Tension::Editor::ViewportPointer drag = press;
	drag.LeftPressed = false;
	REQUIRE(session.GetViewport().GetCamera().WorldToScreen(draggedPoint, 320.0f, 240.0f, x, y));
	drag.X = x;
	drag.Y = y;
	CHECK(session.ApplyViewportPointer(drag).TransformChanged);
	CHECK(session.GetScene().GetTranslation(box).y == doctest::Approx(2.0f).epsilon(0.15));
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
	CHECK(script->Name == "move");
	CHECK(session.Undo());
	CHECK_FALSE(session.GetScene().HasComponent<Tension::ScriptComponent>(session.GetScene().FindEntity("Prop")));
}

TEST_CASE("Rotate and scale gizmos undo the shape and its child")
{
	Tension::Editor::EditorSession session;
	const Tension::Entity box = session.CreateShape(Tension::PrimitiveShape::Cube);
	REQUIRE(box);
	const Tension::Entity child = session.CreateEntity("Child");
	REQUIRE(child);
	CHECK(session.SetTranslation({2.0f, 0.0f, 0.0f}));
	CHECK(session.Select(box));
	CHECK(session.SetParent(child, box));
	session.SetViewportSize(320, 240);

	const float length = session.GetViewport().GizmoLength(session.GetScene());
	float x = 0.0f;
	float y = 0.0f;
	session.GetViewport().SetTool(Tension::Editor::ViewportTool::Rotate);
	REQUIRE(
		session.GetViewport().GetCamera().WorldToScreen(Tension::Vector3(length, 0.0f, 0.0f), 320.0f, 240.0f, x, y));
	Tension::Editor::ViewportPointer press;
	press.X = x;
	press.Y = y;
	press.LeftDown = true;
	press.LeftPressed = true;
	session.ApplyViewportPointer(press);
	REQUIRE(
		session.GetViewport().GetCamera().WorldToScreen(Tension::Vector3(0.0f, 0.0f, length), 320.0f, 240.0f, x, y));
	Tension::Editor::ViewportPointer drag = press;
	drag.LeftPressed = false;
	drag.X = x;
	drag.Y = y;
	CHECK(session.ApplyViewportPointer(drag).TransformChanged);
	session.ApplyViewportPointer({});
	const Tension::Vector3 rotated = session.GetScene().GetTranslation(child);
	CHECK(glm::length(rotated - Tension::Vector3(2.0f, 0.0f, 0.0f)) > 0.5f);
	CHECK(session.Undo());
	CHECK(session.GetScene().GetTranslation(session.GetScene().FindEntity("Child")).x ==
		  doctest::Approx(2.0f).epsilon(0.05));
	CHECK(session.Redo());
	CHECK(glm::length(session.GetScene().GetTranslation(session.GetScene().FindEntity("Child")) - rotated) < 0.05f);

	CHECK(session.Undo());
	CHECK(session.Select(session.GetScene().FindEntity("Cube")));
	session.GetViewport().SetTool(Tension::Editor::ViewportTool::Scale);
	const Tension::Vector3 axisPoint(length * 0.75f, 0.0f, 0.0f);
	const Tension::Vector3 draggedPoint(length * 0.75f + 2.0f, 0.0f, 0.0f);
	REQUIRE(session.GetViewport().GetCamera().WorldToScreen(axisPoint, 320.0f, 240.0f, x, y));
	press.X = x;
	press.Y = y;
	session.ApplyViewportPointer(press);
	REQUIRE(session.GetViewport().GetCamera().WorldToScreen(draggedPoint, 320.0f, 240.0f, x, y));
	drag.X = x;
	drag.Y = y;
	CHECK(session.ApplyViewportPointer(drag).TransformChanged);
	session.ApplyViewportPointer({});
	CHECK(session.GetScene().GetScale(session.GetScene().FindEntity("Cube")).x > 1.5f);
	CHECK(session.GetScene().GetTranslation(session.GetScene().FindEntity("Child")).x > 2.5f);
	CHECK(session.Undo());
	CHECK(session.GetScene().GetScale(session.GetScene().FindEntity("Cube")).x == doctest::Approx(1.0f).epsilon(0.05));
	CHECK(session.GetScene().GetTranslation(session.GetScene().FindEntity("Child")).x ==
		  doctest::Approx(2.0f).epsilon(0.05));
}

TEST_CASE("Play shows the scene camera and the authored light")
{
	Tension::Editor::EditorSession session;
	const Tension::Entity cameraEntity = session.CreateCamera();
	REQUIRE(cameraEntity);
	CHECK(session.SetTranslation({4.0f, 1.0f, 0.0f}));
	std::string error;
	const Tension::RenderWorld editing = session.BuildRenderWorld(error);
	CHECK(error.empty());
	CHECK(editing.SceneCamera.Position().x == doctest::Approx(0.0f).epsilon(0.05));
	CHECK(editing.Sun.Direction.y == doctest::Approx(-1.0f));

	CHECK(session.EnterPlay());
	const Tension::RenderWorld playing = session.BuildRenderWorld(error);
	CHECK(playing.SceneCamera.Position().x == doctest::Approx(4.0f));
	CHECK(playing.SceneCamera.Position().y == doctest::Approx(1.0f));
	CHECK(session.StopPlay());
	const Tension::RenderWorld stopped = session.BuildRenderWorld(error);
	CHECK(stopped.SceneCamera.Position().x == doctest::Approx(0.0f).epsilon(0.05));

	CHECK(session.Select(session.GetScene().FindEntity("Camera")));
	const Tension::Entity light = session.CreateLight();
	REQUIRE(light);
	Tension::DirectionalLightComponent dim;
	dim.Color = {0.1f, 0.2f, 0.3f};
	dim.Intensity = 3.0f;
	CHECK(session.SetLight(dim));
	const Tension::RenderWorld lit = session.BuildRenderWorld(error);
	CHECK(lit.Sun.Color.z == doctest::Approx(0.3f));
	CHECK(lit.Sun.Intensity == doctest::Approx(3.0f));
	CHECK(glm::length(lit.Sun.Direction - glm::normalize(Tension::Vector3(-0.3f, -1.0f, -0.2f))) < 0.05f);
	CHECK(session.Undo());
	const Tension::RenderWorld restored = session.BuildRenderWorld(error);
	CHECK(glm::length(restored.Sun.Direction - glm::normalize(Tension::Vector3(-0.3f, -1.0f, -0.2f))) < 0.05f);
	CHECK(restored.Sun.Intensity == doctest::Approx(1.0f));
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
	const Tension::RenderWorld world = session.BuildRenderWorld(error);
	CHECK(error.empty());
	CHECK(world.Instances.size() == 1);
}

TEST_CASE("Editor viewport frame carries image-based light, soft shadows, SSAO, and tonemapping")
{
	const std::filesystem::path directory = std::filesystem::temp_directory_path() / "tension-editor-lighting";
	std::filesystem::remove_all(directory);
	std::filesystem::create_directories(directory);
	WriteRadiance(directory / "studio.hdr", 0.2f, 0.8f, 0.4f);

	Tension::Editor::EditorSession session;
	session.SetAssetRoot(directory);
	std::string error;
	const Tension::RenderWorld neutral = session.BuildRenderWorld(error);
	CHECK(error.empty());
	CHECK(neutral.Environment == nullptr);
	CHECK(neutral.Shadows.TapCount > 1);
	CHECK(neutral.Shadows.LightSize > 0.0f);
	CHECK(neutral.Shadows.MaxSoftnessTexels > 1.0f);
	CHECK(neutral.AmbientOcclusion.SampleCount > 1);
	CHECK(neutral.AmbientOcclusion.Radius > 0.0f);
	CHECK(neutral.Hdr.Operator == Tension::TonemapOperator::Aces);
	CHECK(neutral.Hdr.Exposure == doctest::Approx(1.0f));

	CHECK(session.SetEnvironment("studio.hdr"));
	CHECK(session.SetExposure(2.5f));
	REQUIRE(session.CreateShape(Tension::PrimitiveShape::Cube));
	const Tension::RenderWorld lit = session.BuildRenderWorld(error);
	CHECK(error.empty());
	REQUIRE(lit.Environment != nullptr);
	CHECK(lit.Environment->IsValid());
	const Tension::Vector3 irradiance = lit.Environment->SampleIrradiance(Tension::Vector3(0.2f, 0.9f, -0.3f));
	CHECK(irradiance.x == doctest::Approx(0.2f).epsilon(0.05));
	CHECK(irradiance.y == doctest::Approx(0.8f).epsilon(0.05));
	CHECK(irradiance.z == doctest::Approx(0.4f).epsilon(0.05));
	CHECK(lit.Hdr.Exposure == doctest::Approx(2.5f));
	CHECK(lit.Environment->Specular().size() > 1);

	const Tension::RenderWorld again = session.BuildRenderWorld(error);
	CHECK(again.Environment == lit.Environment);

	const std::unique_ptr<Tension::GraphicsDevice> device =
		Tension::GraphicsDevice::Create(Tension::GraphicsApi::Vulkan);
	REQUIRE(device != nullptr);
	CHECK_FALSE(device->IsAcquired());
	Tension::Renderer renderer(*device);
	const Tension::RenderSubmission submission = renderer.Draw(lit);
	CHECK(submission.Gpu == Tension::GpuSubmitStatus::NotAcquired);
	REQUIRE(submission.Frame.has_value());
	CHECK(submission.Frame->UsingNeutralEnvironment == false);
	CHECK(submission.Frame->Environment == lit.Environment);
	CHECK(submission.Frame->Shadows.LightSize == doctest::Approx(lit.Shadows.LightSize));
	CHECK(submission.Frame->ShadowPcfOffsets.size() == static_cast<std::size_t>(lit.Shadows.TapCount));
	CHECK(submission.Frame->AmbientOcclusion.Radius == doctest::Approx(lit.AmbientOcclusion.Radius));
	CHECK(submission.Frame->SsaoSamples.size() == static_cast<std::size_t>(lit.AmbientOcclusion.SampleCount));
	CHECK(submission.Frame->Hdr.Operator == Tension::TonemapOperator::Aces);
	CHECK(submission.Frame->Hdr.Exposure == doctest::Approx(2.5f));

	const std::filesystem::path scenePath = directory / "lit.tscene";
	CHECK(session.Save(scenePath));
	Tension::Editor::EditorSession loaded;
	CHECK(loaded.Load(scenePath));
	CHECK(loaded.GetScene().GetLighting().Environment == "studio.hdr");
	CHECK(loaded.GetScene().GetLighting().Exposure == doctest::Approx(2.5f));

	CHECK(session.Undo());
	CHECK_FALSE(session.GetScene().FindEntity("Cube"));
	CHECK(session.GetScene().GetLighting().Exposure == doctest::Approx(2.5f));
	CHECK(session.Undo());
	CHECK(session.GetScene().GetLighting().Exposure == doctest::Approx(1.0f));
	CHECK(session.GetScene().GetLighting().Environment == "studio.hdr");
	CHECK(session.Undo());
	CHECK(session.GetScene().GetLighting().Environment.empty());
	CHECK_FALSE(session.SetEnvironment("missing.hdr"));
}

TEST_CASE("Editor console records a device error")
{
	Tension::Editor::EditorConsole console;
	console.Push(Tension::LogLevel::Error, "Vulkan device creation failed");
	REQUIRE(console.Lines().size() == 1);
	CHECK(console.Lines()[0].find("Vulkan device creation failed") != std::string::npos);
	console.Clear();
	CHECK(console.Lines().empty());
}

TEST_CASE("Runtime executable has no editor command surface")
{
	CHECK(FileContains(TENSION_EDITOR_EXECUTABLE, "pick-gizmo"));
	CHECK_FALSE(FileContains(TENSION_RUNTIME_EXECUTABLE, "pick-gizmo"));
	CHECK_FALSE(FileContains(TENSION_RUNTIME_EXECUTABLE, "create-prefab"));
}
