#include <doctest/doctest.h>

#include "EditorSession.h"
#include "RuntimeLayer.h"

#include "Tension/Core/Application.h"
#include "Tension/Renderer/RenderScene.h"
#include "Tension/Scene/SceneDocument.h"
#include "TensionTestPaths.h"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>

#if !defined(_WIN32)
#include <sys/wait.h>
#endif

namespace
{

	struct FeatureSceneRun
	{
		std::filesystem::path Directory;
		std::filesystem::path Scene;
		std::string EditorLog;
		int Status = -1;
	};

	void CopyTree(const std::filesystem::path& from, const std::filesystem::path& to)
	{
		std::filesystem::remove_all(to);
		std::filesystem::create_directories(to);
		for (const std::filesystem::directory_entry& entry : std::filesystem::recursive_directory_iterator(from))
		{
			const std::filesystem::path relative = std::filesystem::relative(entry.path(), from);
			const std::filesystem::path target = to / relative;
			if (entry.is_directory())
			{
				std::filesystem::create_directories(target);
				continue;
			}

			if (!entry.is_regular_file())
				continue;

			std::filesystem::create_directories(target.parent_path());
			std::filesystem::copy_file(entry.path(), target, std::filesystem::copy_options::overwrite_existing);
		}
	}

	std::string ReadFile(const std::filesystem::path& path)
	{
		std::ifstream file(path, std::ios::binary);
		return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
	}

	std::string ShellCommand(std::string_view command)
	{
#if defined(_WIN32)
		// std::system invokes cmd /c. A leading quote makes cmd remove the first and last quote.
		return "\"" + std::string(command) + "\"";
#else
		return std::string(command);
#endif
	}

	int ProcessStatus(int status)
	{
#if defined(_WIN32)
		return status;
#else
		if (status < 0 || !WIFEXITED(status))
			return status == 0 ? 0 : 1;
		return WEXITSTATUS(status);
#endif
	}

	FeatureSceneRun AuthorFeatureScene(const char* name)
	{
		FeatureSceneRun run;
		run.Directory = std::filesystem::temp_directory_path() / name;
		CopyTree(TENSION_FEATURE_TEST_DIRECTORY, run.Directory);
		run.Scene = run.Directory / "feature-test.tscene";

		const std::filesystem::path logPath = run.Directory / "editor.log";
		const std::string command = std::format("\"{}\" --headless --frames 1 --commands \"{}\" > \"{}\" 2>&1",
												std::string(TENSION_EDITOR_EXECUTABLE),
												(run.Directory / "feature-test.commands").string(), logPath.string());
		run.Status = ProcessStatus(std::system(ShellCommand(command).c_str()));
		run.EditorLog = ReadFile(logPath);
		return run;
	}

	void ExpectScript(const Tension::Scene& scene, Tension::Entity entity, std::string_view needle)
	{
		const Tension::ScriptComponent* script = scene.TryGetComponent<Tension::ScriptComponent>(entity);
		REQUIRE(script != nullptr);
		CHECK(script->Source.find(needle) != std::string::npos);
	}

	template <typename T> const T& Component(const Tension::Scene& scene, Tension::Entity entity)
	{
		const T* component = scene.TryGetComponent<T>(entity);
		REQUIRE(component != nullptr);
		return *component;
	}

	const Tension::RenderItem* FindItem(const Tension::RenderScene& world, float x, float y)
	{
		for (const Tension::RenderItem& item : world.Items)
		{
			if (std::abs(item.Transform[3].x - x) < 0.01f && std::abs(item.Transform[3].y - y) < 0.01f)
				return &item;
		}
		return nullptr;
	}

} // namespace

TEST_CASE("Editor commands author the feature scene")
{
	const FeatureSceneRun run = AuthorFeatureScene("tension-feature-author");
	INFO(run.EditorLog);
	CHECK(run.Status == 0);
	CHECK(run.EditorLog.find("tension> error") == std::string::npos);
	REQUIRE(std::filesystem::is_regular_file(run.Scene));

	Tension::Scene scene;
	const Tension::SceneDocumentResult loaded = Tension::SceneDocument::Load(scene, run.Scene);
	REQUIRE(loaded.Ok);
	CHECK(scene.GetEntityCount() == 18);
	const std::optional<Tension::RaycastHit> authoredHit =
		scene.Raycast(Tension::Vector3(0.0f, 2.0f, 0.0f), Tension::Vector3(0.0f, 0.0f, -1.0f), 10.0f);
	REQUIRE(authoredHit.has_value());
	CHECK(scene.GetTag(authoredHit->Target) == "Wall");
	CHECK(authoredHit->Distance == doctest::Approx(3.5f).epsilon(0.02f));
	CHECK(scene.GetGravity().y == doctest::Approx(-4.0f));
	CHECK_FALSE(scene.FindEntity("Director"));
	CHECK_FALSE(scene.FindEntity("Crate"));

	const Tension::Entity floor = scene.FindEntity("Floor");
	REQUIRE(floor);
	CHECK(scene.GetTranslation(floor).y == doctest::Approx(-0.5f));
	CHECK(scene.GetBodyType(floor) == Tension::BodyType::Static);
	const Tension::BoxColliderComponent* floorBox = scene.TryGetComponent<Tension::BoxColliderComponent>(floor);
	REQUIRE(floorBox != nullptr);
	CHECK(floorBox->HalfExtents.x == doctest::Approx(8.0f));
	CHECK(floorBox->HalfExtents.y == doctest::Approx(0.5f));
	CHECK(floorBox->Friction == doctest::Approx(0.9f));
	CHECK(floorBox->Restitution == doctest::Approx(0.0f));
	CHECK_FALSE(floorBox->IsTrigger);
	CHECK(Component<Tension::MeshComponent>(scene, floor).AssetPath == "assets/triangle.gltf");
	const Tension::MaterialComponent* floorMaterial = scene.TryGetComponent<Tension::MaterialComponent>(floor);
	REQUIRE(floorMaterial != nullptr);
	CHECK(floorMaterial->Name == "Floor");
	CHECK(floorMaterial->BaseColorFactor.x == doctest::Approx(0.45f));
	CHECK(floorMaterial->MetallicFactor == doctest::Approx(0.0f));
	CHECK(floorMaterial->RoughnessFactor == doctest::Approx(0.85f));
	CHECK(floorMaterial->EmissiveFactor.x == doctest::Approx(0.0f));

	const Tension::Entity wall = scene.FindEntity("Wall");
	REQUIRE(wall);
	CHECK(scene.GetTranslation(wall).z == doctest::Approx(-4.0f));
	CHECK(scene.GetBodyType(wall) == Tension::BodyType::Static);
	const Tension::BoxColliderComponent* wallBox = scene.TryGetComponent<Tension::BoxColliderComponent>(wall);
	REQUIRE(wallBox != nullptr);
	CHECK(wallBox->HalfExtents.y == doctest::Approx(1.0f));
	CHECK(Component<Tension::MeshComponent>(scene, wall).AssetPath == "assets/triangle.gltf");
	CHECK(Component<Tension::MaterialComponent>(scene, wall).Name == "Wall");

	const Tension::Entity drop = scene.FindEntity("Drop");
	REQUIRE(drop);
	CHECK(scene.GetTranslation(drop).x == doctest::Approx(2.0f));
	CHECK(scene.GetTranslation(drop).y == doctest::Approx(4.0f));
	CHECK(scene.GetRotationEuler(drop).y == doctest::Approx(0.2f).epsilon(0.02f));
	CHECK(scene.GetBodyType(drop) == Tension::BodyType::Dynamic);
	CHECK(scene.GetMass(drop) == doctest::Approx(1.5f));
	const Tension::RigidBodyComponent* dropBody = scene.TryGetComponent<Tension::RigidBodyComponent>(drop);
	REQUIRE(dropBody != nullptr);
	CHECK(dropBody->LinearDamping == doctest::Approx(0.05f));
	CHECK(dropBody->AngularDamping == doctest::Approx(0.1f));
	CHECK(dropBody->GravityEnabled);
	CHECK(dropBody->RotationLocked);
	const Tension::BoxColliderComponent* dropBox = scene.TryGetComponent<Tension::BoxColliderComponent>(drop);
	REQUIRE(dropBox != nullptr);
	CHECK(dropBox->HalfExtents.x == doctest::Approx(0.5f));
	CHECK(dropBox->Friction == doctest::Approx(0.4f));
	CHECK(dropBox->Restitution == doctest::Approx(0.0f));
	const Tension::MaterialComponent* dropMaterial = scene.TryGetComponent<Tension::MaterialComponent>(drop);
	REQUIRE(dropMaterial != nullptr);
	CHECK(dropMaterial->Name == "Drop");
	CHECK(dropMaterial->BaseColorFactor.y == doctest::Approx(0.15f));
	CHECK(dropMaterial->MetallicFactor == doctest::Approx(0.1f));
	CHECK(dropMaterial->RoughnessFactor == doctest::Approx(0.45f));
	CHECK(dropMaterial->EmissiveFactor.x == doctest::Approx(0.05f));
	ExpectScript(scene, drop, "AreColliding");

	const Tension::Entity ball = scene.FindEntity("Ball");
	REQUIRE(ball);
	CHECK(scene.GetBodyType(ball) == Tension::BodyType::Dynamic);
	const Tension::SphereColliderComponent* ballSphere = scene.TryGetComponent<Tension::SphereColliderComponent>(ball);
	REQUIRE(ballSphere != nullptr);
	CHECK(ballSphere->Radius == doctest::Approx(0.35f));
	CHECK(ballSphere->Friction == doctest::Approx(0.25f));
	CHECK(ballSphere->Restitution == doctest::Approx(0.3f));
	CHECK_FALSE(ballSphere->IsTrigger);
	CHECK(scene.TryGetComponent<Tension::MaterialComponent>(ball)->Name == "Ball");

	const Tension::Entity pill = scene.FindEntity("Pill");
	REQUIRE(pill);
	CHECK(scene.GetBodyType(pill) == Tension::BodyType::Kinematic);
	const Tension::RigidBodyComponent* pillBody = scene.TryGetComponent<Tension::RigidBodyComponent>(pill);
	REQUIRE(pillBody != nullptr);
	CHECK_FALSE(pillBody->GravityEnabled);
	CHECK(pillBody->RotationLocked);
	CHECK(pillBody->LinearDamping == doctest::Approx(0.0f));
	CHECK(pillBody->LinearVelocity.z == doctest::Approx(1.0f));
	CHECK(pillBody->AngularVelocity.y == doctest::Approx(0.5f));
	const Tension::CapsuleColliderComponent* pillCapsule =
		scene.TryGetComponent<Tension::CapsuleColliderComponent>(pill);
	REQUIRE(pillCapsule != nullptr);
	CHECK(pillCapsule->Radius == doctest::Approx(0.25f));
	CHECK(pillCapsule->Height == doctest::Approx(1.1f));
	CHECK(pillCapsule->Friction == doctest::Approx(0.6f));
	CHECK(pillCapsule->Restitution == doctest::Approx(0.05f));
	CHECK_FALSE(pillCapsule->IsTrigger);
	CHECK(scene.TryGetComponent<Tension::MaterialComponent>(pill)->Name == "Pill");

	const Tension::Entity offset = scene.FindEntity("OffsetBox");
	REQUIRE(offset);
	CHECK(scene.GetBodyType(offset) == Tension::BodyType::Static);
	const Tension::BoxColliderComponent* offsetBox = scene.TryGetComponent<Tension::BoxColliderComponent>(offset);
	REQUIRE(offsetBox != nullptr);
	CHECK(offsetBox->HalfExtents.y == doctest::Approx(0.25f));
	CHECK(offsetBox->Offset.x == doctest::Approx(0.1f));
	CHECK(offsetBox->Offset.y == doctest::Approx(0.2f));
	CHECK(offsetBox->Offset.z == doctest::Approx(0.3f));
	CHECK(offsetBox->Friction == doctest::Approx(0.55f));
	CHECK(offsetBox->Restitution == doctest::Approx(0.15f));

	const Tension::Entity sensor = scene.FindEntity("Sensor");
	REQUIRE(sensor);
	CHECK(scene.GetTranslation(sensor).z == doctest::Approx(3.0f));
	CHECK(scene.GetBodyType(sensor) == Tension::BodyType::Static);
	const Tension::SphereColliderComponent* sensorSphere =
		scene.TryGetComponent<Tension::SphereColliderComponent>(sensor);
	REQUIRE(sensorSphere != nullptr);
	CHECK(sensorSphere->Radius == doctest::Approx(0.75f));
	CHECK(sensorSphere->IsTrigger);

	const Tension::Entity probe = scene.FindEntity("Probe");
	REQUIRE(probe);
	CHECK(scene.GetBodyType(probe) == Tension::BodyType::Dynamic);
	CHECK_FALSE(Component<Tension::RigidBodyComponent>(scene, probe).GravityEnabled);
	CHECK(Component<Tension::BoxColliderComponent>(scene, probe).HalfExtents.x == doctest::Approx(0.2f));
	ExpectScript(scene, probe, "IsTriggerOverlapping");

	const Tension::Entity pusher = scene.FindEntity("Pusher");
	REQUIRE(pusher);
	CHECK(scene.GetTranslation(pusher).y == doctest::Approx(30.0f));
	CHECK(scene.GetBodyType(pusher) == Tension::BodyType::Dynamic);
	CHECK(scene.GetMass(pusher) == doctest::Approx(2.0f));
	CHECK_FALSE(Component<Tension::RigidBodyComponent>(scene, pusher).GravityEnabled);
	CHECK(Component<Tension::RigidBodyComponent>(scene, pusher).LinearDamping == doctest::Approx(0.0f));
	CHECK_FALSE(scene.HasComponent<Tension::BoxColliderComponent>(pusher));

	const Tension::Entity templ = scene.FindEntity("Template");
	REQUIRE(templ);
	CHECK(scene.GetTranslation(templ).x == doctest::Approx(8.0f));
	CHECK(scene.GetRotationEuler(templ).y == doctest::Approx(0.3f).epsilon(0.02f));
	CHECK(scene.GetScale(templ).x == doctest::Approx(2.0f));
	CHECK(scene.GetScale(templ).y == doctest::Approx(3.0f));
	CHECK(scene.GetScale(templ).z == doctest::Approx(4.0f));
	CHECK(Component<Tension::MeshComponent>(scene, templ).AssetPath == "assets/triangle.gltf");
	CHECK(Component<Tension::MaterialComponent>(scene, templ).Name == "Template");
	CHECK_FALSE(scene.HasComponent<Tension::RigidBodyComponent>(templ));
	CHECK_FALSE(scene.HasComponent<Tension::ScriptComponent>(templ));

	const Tension::Entity feature = scene.FindEntity("Feature");
	REQUIRE(feature);
	CHECK_FALSE(scene.HasComponent<Tension::RigidBodyComponent>(feature));
	ExpectScript(scene, feature, "SpawnPrefab");
	ExpectScript(scene, feature, "SetScript");

	const Tension::Entity shapes = scene.FindEntity("Shapes");
	REQUIRE(shapes);
	CHECK(scene.GetTranslation(shapes).x == doctest::Approx(-8.0f));
	CHECK_FALSE(scene.HasComponent<Tension::BoxColliderComponent>(shapes));
	ExpectScript(scene, shapes, "AddCapsuleCollider");

	const Tension::Entity sacrifice = scene.FindEntity("Sacrifice");
	REQUIRE(sacrifice);
	ExpectScript(scene, sacrifice, "OnDestroy");

	const Tension::Entity late = scene.FindEntity("Late");
	REQUIRE(late);
	CHECK(scene.GetTranslation(late).z == doctest::Approx(5.0f));
	CHECK_FALSE(scene.HasComponent<Tension::ScriptComponent>(late));

	const Tension::Entity crate = scene.FindPrefab("Crate");
	REQUIRE(crate);
	CHECK(scene.IsPrefab(crate));
	CHECK(scene.GetPrefabName(crate) == "Crate");
	CHECK(scene.GetTranslation(crate).x == doctest::Approx(20.0f));
	CHECK(scene.GetTranslation(crate).y == doctest::Approx(12.0f));
	CHECK(scene.GetScale(crate).x == doctest::Approx(1.5f));
	CHECK(scene.GetBodyType(crate) == Tension::BodyType::Dynamic);
	CHECK(Component<Tension::BoxColliderComponent>(scene, crate).HalfExtents.x == doctest::Approx(0.4f));
	CHECK(Component<Tension::MeshComponent>(scene, crate).AssetPath == "assets/triangle.gltf");
	CHECK(Component<Tension::MaterialComponent>(scene, crate).Name == "Crate");
	ExpectScript(scene, crate, "SpawnedCrate");

	Tension::Editor::EditorSession session;
	CHECK(session.Load(run.Scene));
	std::string worldError;
	const Tension::RenderScene world = session.BuildRenderScene(worldError);
	CHECK(worldError.empty());
	CHECK(world.Items.size() == 6);
	const Tension::RenderItem* dropItem = FindItem(world, 2.0f, 4.0f);
	REQUIRE(dropItem != nullptr);
	REQUIRE(dropItem->Geometry != nullptr);
	CHECK(dropItem->HasOverride);
	CHECK(dropItem->Override.Emissive.x == doctest::Approx(0.05f));
	CHECK(dropItem->Override.Roughness == doctest::Approx(0.45f));
	CHECK(dropItem->Geometry->Primitives.size() == 1);
	const Tension::RenderItem* floorItem = FindItem(world, 0.0f, -0.5f);
	REQUIRE(floorItem != nullptr);
	CHECK(floorItem->Override.Roughness == doctest::Approx(0.85f));
	CHECK(world.Lights.size() == 2);
	CHECK(world.HasSun);
	CHECK(world.Environment.Hdri != nullptr);
	CHECK(world.Post.Tonemap == Tension::Tonemapper::AgX);
}

TEST_CASE("Feature scene runs every component and the scripting API")
{
	const FeatureSceneRun run = AuthorFeatureScene("tension-feature-run");
	INFO(run.EditorLog);
	REQUIRE(run.Status == 0);
	REQUIRE(std::filesystem::is_regular_file(run.Scene));

	const std::filesystem::path runtimeLog = run.Directory / "runtime.log";
	const std::string runtimeCommand =
		std::format("\"{}\" --headless --frames 4 --scene \"{}\" > \"{}\" 2>&1",
					std::string(TENSION_RUNTIME_EXECUTABLE), run.Scene.string(), runtimeLog.string());
	const int runtimeStatus = ProcessStatus(std::system(ShellCommand(runtimeCommand).c_str()));
	INFO(ReadFile(runtimeLog));
	CHECK(runtimeStatus == 0);

	Tension::ApplicationSpec spec;
	spec.Name = "Feature Scene";
	spec.Headless = true;
	spec.MaxFrames = 1;
	Tension::Application application(spec);
	auto layer = std::make_unique<Tension::RuntimeLayer>(run.Scene);
	Tension::RuntimeLayer* runtime = layer.get();
	application.PushLayer(std::move(layer));

	const auto step = [&]() { runtime->OnUpdate(Tension::Timestep(Tension::Scene::PhysicsStepSeconds)); };
	step();
	INFO(runtime->GetLastError());
	CHECK(runtime->GetLastError().empty());
	const Tension::Scene& scene = runtime->GetScene();
	INFO(scene.GetLastScriptError());
	CHECK(scene.GetLastScriptError().empty());

	// The script drew its interface on the first update.
	REQUIRE(scene.GetUiCommands().size() == 2);
	CHECK(scene.GetUiCommands()[0].Type == Tension::UiCommand::Kind::Text);
	CHECK(scene.GetUiCommands()[0].Text == "Score 10");
	CHECK(scene.GetUiCommands()[0].FontSize == doctest::Approx(28.0f));
	CHECK(scene.GetUiCommands()[0].Align == doctest::Approx(0.5f));
	CHECK(scene.GetUiCommands()[1].Type == Tension::UiCommand::Kind::Rect);
	CHECK(scene.GetUiCommands()[1].Size.x == doctest::Approx(100.0f));
	CHECK(scene.GetUiCommands()[1].Color.a == doctest::Approx(0.5f));

	const Tension::Entity renamed = scene.FindEntity("Renamed");
	REQUIRE(renamed);
	CHECK(scene.GetTranslation(renamed).x == doctest::Approx(1.0f));
	CHECK(scene.GetTranslation(renamed).y == doctest::Approx(2.0f));
	CHECK(scene.GetTranslation(renamed).z == doctest::Approx(3.0f));
	CHECK(scene.GetRotationEuler(renamed).y == doctest::Approx(0.4f).epsilon(0.02f));
	CHECK(scene.GetScale(renamed).x == doctest::Approx(2.0f));
	CHECK(scene.GetScale(renamed).y == doctest::Approx(3.0f));
	CHECK(scene.GetScale(renamed).z == doctest::Approx(4.0f));
	CHECK(scene.FindEntity("SawAlive"));
	CHECK(scene.FindEntity("SawFound"));
	CHECK(scene.FindEntity("SawTag"));
	CHECK(scene.GetTranslation(scene.FindEntity("PositionRead")).y == doctest::Approx(2.0f));
	CHECK(scene.GetTranslation(scene.FindEntity("RotationRead")).y == doctest::Approx(0.4f).epsilon(0.02f));
	CHECK(scene.GetTranslation(scene.FindEntity("ScaleRead")).z == doctest::Approx(4.0f));

	const Tension::Entity body = scene.FindEntity("ApiBody");
	REQUIRE(body);
	CHECK(scene.FindEntity("SawDynamic"));
	CHECK(scene.FindEntity("SawMass"));
	CHECK(scene.GetBodyType(body) == Tension::BodyType::Kinematic);
	CHECK(scene.GetMass(body) == doctest::Approx(4.0f));
	const Tension::RigidBodyComponent* apiBody = scene.TryGetComponent<Tension::RigidBodyComponent>(body);
	REQUIRE(apiBody != nullptr);
	CHECK(apiBody->LinearDamping == doctest::Approx(0.2f));
	CHECK(apiBody->AngularDamping == doctest::Approx(0.3f));
	CHECK_FALSE(apiBody->GravityEnabled);
	CHECK(apiBody->RotationLocked);
	CHECK(scene.GetTranslation(scene.FindEntity("LinearProof")).x == doctest::Approx(1.0f));
	CHECK(scene.GetTranslation(scene.FindEntity("LinearProof")).y == doctest::Approx(2.0f));
	CHECK(scene.GetTranslation(scene.FindEntity("LinearProof")).z == doctest::Approx(3.0f));
	CHECK(scene.GetTranslation(scene.FindEntity("AngularProof")).x == doctest::Approx(0.1f));
	CHECK(scene.GetTranslation(scene.FindEntity("AngularProof")).y == doctest::Approx(0.2f));
	CHECK(scene.GetTranslation(scene.FindEntity("AngularProof")).z == doctest::Approx(0.3f));

	const Tension::Entity stripped = scene.FindEntity("Stripped");
	REQUIRE(stripped);
	CHECK(scene.HasComponent<Tension::RigidBodyComponent>(stripped));

	const Tension::Entity pusher = scene.FindEntity("Pusher");
	REQUIRE(pusher);
	CHECK(scene.GetLinearVelocity(pusher).x == doctest::Approx(1.0f).epsilon(0.08f));
	CHECK(scene.GetLinearVelocity(pusher).y == doctest::Approx(2.0f).epsilon(0.05f));
	CHECK(scene.GetLinearVelocity(pusher).z == doctest::Approx(0.0f).epsilon(0.05f));

	CHECK(scene.GetTranslation(scene.FindEntity("GravityRead")).y == doctest::Approx(-4.0f));
	CHECK(scene.GetGravity().y == doctest::Approx(-5.0f));

	const Tension::Entity rayHit = scene.FindEntity("RayHit");
	REQUIRE(rayHit);
	CHECK(scene.FindEntity("SawWall"));
	CHECK(scene.GetTranslation(rayHit).x == doctest::Approx(3.5f).epsilon(0.02f));
	const Tension::Entity rayPoint = scene.FindEntity("RayPoint");
	REQUIRE(rayPoint);
	CHECK(scene.GetTranslation(rayPoint).x == doctest::Approx(0.0f).epsilon(0.05f));
	CHECK(scene.GetTranslation(rayPoint).y == doctest::Approx(2.0f).epsilon(0.05f));
	CHECK(scene.GetTranslation(rayPoint).z == doctest::Approx(-3.5f).epsilon(0.05f));
	CHECK(scene.GetTranslation(rayHit).y == doctest::Approx(0.0f).epsilon(0.05f));
	CHECK(scene.GetTranslation(rayHit).z == doctest::Approx(1.0f).epsilon(0.05f));

	const Tension::Entity shapes = scene.FindEntity("Shapes");
	REQUIRE(shapes);
	CHECK(scene.GetBodyType(shapes) == Tension::BodyType::Static);
	const Tension::BoxColliderComponent* createdBox = scene.TryGetComponent<Tension::BoxColliderComponent>(shapes);
	REQUIRE(createdBox != nullptr);
	CHECK(createdBox->HalfExtents.x == doctest::Approx(1.0f));
	CHECK(createdBox->HalfExtents.y == doctest::Approx(2.0f));
	CHECK(createdBox->HalfExtents.z == doctest::Approx(3.0f));
	CHECK(createdBox->Offset.x == doctest::Approx(0.1f));
	CHECK(createdBox->Offset.y == doctest::Approx(0.2f));
	CHECK(createdBox->Offset.z == doctest::Approx(0.3f));
	CHECK(createdBox->Friction == doctest::Approx(0.4f));
	CHECK(createdBox->Restitution == doctest::Approx(0.5f));
	CHECK_FALSE(createdBox->IsTrigger);
	CHECK_FALSE(scene.HasComponent<Tension::SphereColliderComponent>(shapes));
	CHECK_FALSE(scene.HasComponent<Tension::CapsuleColliderComponent>(shapes));

	const Tension::Entity sacrifice = scene.FindEntity("Sacrifice");
	REQUIRE(sacrifice);
	CHECK_FALSE(scene.FindEntity("SpawnedCopy"));
	CHECK_FALSE(scene.FindEntity("SpawnedCrate"));
	CHECK_FALSE(scene.FindEntity("Replacement"));
	CHECK(scene.GetTag(scene.FindEntity("Late")) == "Late");

	step();
	INFO(scene.GetLastScriptError());
	CHECK(scene.GetLastScriptError().empty());
	CHECK_FALSE(scene.HasComponent<Tension::RigidBodyComponent>(stripped));
	CHECK_FALSE(scene.IsAlive(sacrifice));
	const Tension::Entity replacement = scene.FindEntity("Replacement");
	REQUIRE(replacement);
	CHECK(scene.GetTranslation(replacement).x == doctest::Approx(9.0f));
	CHECK(scene.GetTranslation(replacement).y == doctest::Approx(8.0f));
	CHECK(scene.GetTranslation(replacement).z == doctest::Approx(7.0f));

	const Tension::Entity copy = scene.FindEntity("SpawnedCopy");
	REQUIRE(copy);
	CHECK(scene.GetTranslation(copy).x == doctest::Approx(8.0f));
	CHECK(scene.GetRotationEuler(copy).y == doctest::Approx(0.3f).epsilon(0.02f));
	CHECK(scene.GetScale(copy).x == doctest::Approx(2.0f));
	CHECK(scene.GetScale(copy).y == doctest::Approx(3.0f));
	CHECK(scene.GetScale(copy).z == doctest::Approx(4.0f));
	CHECK(scene.HasComponent<Tension::MeshComponent>(copy));
	CHECK_FALSE(scene.HasComponent<Tension::RigidBodyComponent>(copy));

	const Tension::Entity spawned = scene.FindEntity("SpawnedCrate");
	REQUIRE(spawned);
	CHECK(scene.GetTranslation(spawned).x == doctest::Approx(20.0f));
	CHECK(scene.GetTranslation(spawned).z == doctest::Approx(1.0f));
	CHECK(scene.GetScale(spawned).x == doctest::Approx(1.5f));
	CHECK(Component<Tension::BoxColliderComponent>(scene, spawned).HalfExtents.x == doctest::Approx(0.4f));
	CHECK(Component<Tension::MeshComponent>(scene, spawned).AssetPath == "assets/triangle.gltf");
	CHECK(Component<Tension::MaterialComponent>(scene, spawned).Name == "Crate");
	CHECK(scene.IsPrefab(scene.FindPrefab("Crate")));
	CHECK(scene.GetTranslation(scene.FindPrefab("Crate")).y == doctest::Approx(12.0f));

	CHECK(scene.GetTranslation(scene.FindEntity("Late")).x == doctest::Approx(6.0f));
	const Tension::Entity probe = scene.FindEntity("Inside");
	REQUIRE(probe);
	CHECK(scene.GetTranslation(probe).y == doctest::Approx(1.0f).epsilon(0.05f));

	const Tension::SphereColliderComponent* createdSphere =
		scene.TryGetComponent<Tension::SphereColliderComponent>(shapes);
	REQUIRE(createdSphere != nullptr);
	CHECK_FALSE(scene.HasComponent<Tension::BoxColliderComponent>(shapes));
	CHECK(createdSphere->Radius == doctest::Approx(0.45f));
	CHECK(createdSphere->Offset.y == doctest::Approx(0.2f));
	CHECK(createdSphere->Friction == doctest::Approx(0.15f));
	CHECK(createdSphere->Restitution == doctest::Approx(0.25f));
	CHECK(createdSphere->IsTrigger);

	step();
	INFO(scene.GetLastScriptError());
	CHECK(scene.GetLastScriptError().empty());
	const Tension::Entity scripted = scene.FindEntity("Scripted");
	REQUIRE(scripted);
	CHECK(scene.GetTranslation(scripted).x == doctest::Approx(6.0f));
	CHECK(scene.GetTranslation(spawned).x ==
		  doctest::Approx(20.0f + Tension::Scene::PhysicsStepSeconds).epsilon(0.02f));
	const Tension::CapsuleColliderComponent* createdCapsule =
		scene.TryGetComponent<Tension::CapsuleColliderComponent>(shapes);
	REQUIRE(createdCapsule != nullptr);
	CHECK_FALSE(scene.HasComponent<Tension::SphereColliderComponent>(shapes));
	CHECK(createdCapsule->Radius == doctest::Approx(0.2f));
	CHECK(createdCapsule->Height == doctest::Approx(1.25f));
	CHECK(createdCapsule->Offset.x == doctest::Approx(0.05f));
	CHECK(createdCapsule->Offset.y == doctest::Approx(0.15f));
	CHECK(createdCapsule->Offset.z == doctest::Approx(0.25f));
	CHECK(createdCapsule->Friction == doctest::Approx(0.35f));
	CHECK(createdCapsule->Restitution == doctest::Approx(0.45f));
	CHECK_FALSE(createdCapsule->IsTrigger);

	step();
	CHECK_FALSE(scene.HasComponent<Tension::BoxColliderComponent>(shapes));
	CHECK_FALSE(scene.HasComponent<Tension::SphereColliderComponent>(shapes));
	CHECK_FALSE(scene.HasComponent<Tension::CapsuleColliderComponent>(shapes));
	CHECK(scene.GetBodyType(shapes) == Tension::BodyType::Static);

	for (int frame = 4; frame < 180; ++frame)
		step();

	INFO(scene.GetLastScriptError());
	CHECK(scene.GetLastScriptError().empty());
	const Tension::Entity landed = scene.FindEntity("Landed");
	REQUIRE(landed);
	const Tension::Vector3 dropPosition = scene.GetTranslation(landed);
	CHECK(dropPosition.y > 0.35f);
	CHECK(dropPosition.y < 0.85f);
	CHECK(dropPosition.x == doctest::Approx(2.0f).epsilon(0.05f));
	CHECK(scene.GetTranslation(scene.FindEntity("Floor")).y == doctest::Approx(-0.5f));
	CHECK(scene.GetTranslation(scene.FindEntity("Wall")).z == doctest::Approx(-4.0f));
	CHECK(scene.GetTranslation(scene.FindEntity("OffsetBox")).x == doctest::Approx(-6.0f));

	const Tension::Vector3 pillPosition = scene.GetTranslation(scene.FindEntity("Pill"));
	CHECK(pillPosition.x == doctest::Approx(6.0f).epsilon(0.05f));
	CHECK(pillPosition.y == doctest::Approx(1.0f).epsilon(0.05f));
	CHECK(pillPosition.z == doctest::Approx(3.0f).epsilon(0.05f));

	const Tension::Vector3 ballPosition = scene.GetTranslation(scene.FindEntity("Ball"));
	CHECK(ballPosition.y > 0.2f);
	CHECK(ballPosition.y < 1.0f);

	const Tension::Vector3 pusherPosition = scene.GetTranslation(pusher);
	CHECK(pusherPosition.x == doctest::Approx(3.0f).epsilon(0.08f));
	CHECK(pusherPosition.y == doctest::Approx(36.0f).epsilon(0.08f));
	CHECK(pusherPosition.z == doctest::Approx(0.0f).epsilon(0.05f));

	CHECK(scene.GetTranslation(spawned).z == doctest::Approx(1.0f).epsilon(0.05f));
	CHECK(scene.GetTranslation(spawned).x > 22.0f);
	CHECK(scene.GetTranslation(scene.FindPrefab("Crate")).x == doctest::Approx(20.0f));
	CHECK(scene.GetTranslation(scene.FindPrefab("Crate")).y == doctest::Approx(12.0f));
	CHECK(scene.GetGravity().y == doctest::Approx(-5.0f));
	CHECK(scene.GetTranslation(probe).y == doctest::Approx(1.0f).epsilon(0.05f));
	CHECK(application.GetWindow() == nullptr);

	// Input, time, view size, direction helpers, materials, and lights from Lua.
	CHECK(scene.FindEntity("SawInput"));
	CHECK(scene.GetTranslation(scene.FindEntity("MouseRead")).x == doctest::Approx(0.0f));
	const Tension::Vector3 screen = scene.GetTranslation(scene.FindEntity("ScreenRead"));
	CHECK(screen.x == doctest::Approx(1280.0f));
	CHECK(screen.y == doctest::Approx(720.0f));
	CHECK(screen.z > 0.0f);
	const Tension::Vector3 forward = scene.GetTranslation(scene.FindEntity("ForwardRead"));
	CHECK(forward.x == doctest::Approx(-1.0f).epsilon(0.001));
	CHECK(forward.z == doctest::Approx(0.0f).epsilon(0.001));
	CHECK(scene.GetTranslation(scene.FindEntity("RightRead")).z == doctest::Approx(-1.0f).epsilon(0.001));
	CHECK(scene.GetTranslation(scene.FindEntity("UpRead")).y == doctest::Approx(1.0f).epsilon(0.001));
	CHECK(scene.GetTranslation(scene.FindEntity("LookRead")).z == doctest::Approx(-1.0f).epsilon(0.001));
	const Tension::Vector3 color = scene.GetTranslation(scene.FindEntity("ColorRead"));
	CHECK(color.x == doctest::Approx(0.2f));
	CHECK(color.y == doctest::Approx(0.4f));
	CHECK(color.z == doctest::Approx(1.4f));
	const Tension::MaterialComponent& painted =
		Component<Tension::MaterialComponent>(scene, scene.FindEntity("Painted"));
	CHECK(painted.EmissiveFactor.z == doctest::Approx(3.0f));
	CHECK(painted.MetallicFactor == doctest::Approx(0.7f));
	CHECK(painted.RoughnessFactor == doctest::Approx(0.3f));

	const Tension::PointLightComponent& lamp = Component<Tension::PointLightComponent>(scene, scene.FindEntity("Lamp"));
	CHECK(lamp.Color.y == doctest::Approx(0.9f));
	CHECK(lamp.Intensity == doctest::Approx(7.0f));
	CHECK(lamp.Range == doctest::Approx(8.0f));
	const Tension::SpotLightComponent& spot = Component<Tension::SpotLightComponent>(scene, scene.FindEntity("Spot"));
	CHECK(spot.Intensity == doctest::Approx(40.0f));
	CHECK(spot.OuterAngle == doctest::Approx(glm::radians(30.0f)));
	CHECK(Component<Tension::DirectionalLightComponent>(scene, scene.FindEntity("Light")).CastShadows);

	const Tension::MaterialComponent& wall = Component<Tension::MaterialComponent>(scene, scene.FindEntity("Wall"));
	CHECK(wall.BaseColorTexture == "assets/checker.png");
	CHECK(wall.UvScale == doctest::Approx(2.0f));

	const Tension::SceneSettings& settings = scene.GetSettings();
	CHECK(settings.Environment == "assets/sky.hdr");
	CHECK(settings.EnvironmentRotation == doctest::Approx(0.5f));
	CHECK(settings.Exposure == doctest::Approx(1.2f));
	CHECK(settings.Tonemap == Tension::ToneMapping::AgX);
	CHECK(settings.BloomStrength == doctest::Approx(0.06f));
	CHECK(settings.AmbientOcclusionRadius == doctest::Approx(0.6f));
	CHECK(settings.ShadowDistance == doctest::Approx(60.0f));
}
