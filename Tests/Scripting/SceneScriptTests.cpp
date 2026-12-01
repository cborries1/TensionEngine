#include <doctest/doctest.h>

#include "Tension/Core/Log.h"
#include "Tension/Scene/Scene.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>
#include <string>

namespace
{

	void Step(Tension::Scene& scene, int frames)
	{
		for (int frame = 0; frame < frames; ++frame)
			scene.OnUpdate(Tension::Timestep(Tension::Scene::PhysicsStepSeconds));
	}

	void Attach(Tension::Scene& scene, Tension::Entity entity, const char* source)
	{
		scene.SetScript(entity, source);
	}

} // namespace

TEST_CASE("Script creates and destroys an entity")
{
	Tension::Scene scene;
	const Tension::Entity host = scene.CreateEntity("Host");
	Attach(scene, host, R"(
		function OnCreate()
			local spawned = Tension.CreateEntity("FromScript")
			Tension.SetPosition(spawned, 3, 4, 5)
		end
		function OnUpdate(dt)
			local found = Tension.FindEntity("FromScript")
			if found ~= nil then
				Tension.DestroyEntity(found)
			end
		end
	)");

	Step(scene, 1);
	const Tension::Entity spawned = scene.FindEntity("FromScript");
	REQUIRE(spawned);
	CHECK(scene.GetTranslation(spawned).x == doctest::Approx(3.0f));
	CHECK(scene.GetTranslation(spawned).y == doctest::Approx(4.0f));
	CHECK(scene.GetTranslation(spawned).z == doctest::Approx(5.0f));

	Step(scene, 1);
	CHECK_FALSE(scene.IsAlive(spawned));
	CHECK_FALSE(scene.FindEntity("FromScript"));
}

TEST_CASE("Spawned prefab script starts on the spawning frame and updates on the next")
{
	Tension::Scene scene;
	const Tension::Entity prefab = scene.CreatePrefab("Child");
	Attach(scene, prefab, R"(
		function OnCreate()
			Tension.SetPosition(entity, 8, 0, 0)
		end
		function OnUpdate(dt)
			Tension.SetPosition(entity, 9, 0, 0)
		end
	)");

	const Tension::Entity spawner = scene.CreateEntity("Spawner");
	Attach(scene, spawner, R"(
		function OnUpdate(dt)
			if Tension.FindEntity("Child") == nil then
				Tension.SpawnPrefab("Child")
			end
		end
	)");

	Step(scene, 1);
	CHECK_FALSE(scene.FindEntity("Child"));

	Step(scene, 1);
	const Tension::Entity child = scene.FindEntity("Child");
	REQUIRE(child);
	CHECK(scene.GetTranslation(child).x == doctest::Approx(8.0f));

	Step(scene, 1);
	CHECK(scene.GetTranslation(child).x == doctest::Approx(9.0f));
	CHECK(scene.IsPrefab(prefab));
	CHECK(scene.GetTranslation(prefab).x == doctest::Approx(0.0f));
}

TEST_CASE("Script environments do not share functions or entity ids")
{
	Tension::Scene scene;
	const char* moveX = R"(
		function OnUpdate(dt)
			local x, y, z = Tension.GetPosition(entity)
			Tension.SetPosition(entity, x + 1, y, z)
		end
	)";
	const char* moveY = R"(
		function OnUpdate(dt)
			local x, y, z = Tension.GetPosition(entity)
			Tension.SetPosition(entity, x, y + 1, z)
		end
	)";

	const Tension::Entity first = scene.CreateEntity("First");
	const Tension::Entity second = scene.CreateEntity("Second");
	Attach(scene, first, moveX);
	Attach(scene, second, moveY);
	Step(scene, 2);

	CHECK(scene.GetTranslation(first).x == doctest::Approx(1.0f));
	CHECK(scene.GetTranslation(first).y == doctest::Approx(0.0f));
	CHECK(scene.GetTranslation(second).x == doctest::Approx(0.0f));
	CHECK(scene.GetTranslation(second).y == doctest::Approx(1.0f));
}

TEST_CASE("Script impulse force and raycast drive the physics world")
{
	Tension::Scene scene;
	const Tension::Entity pushed = scene.CreateEntity("Pushed");
	Attach(scene, pushed, R"(
		function OnCreate()
			Tension.AddRigidBody(entity, "dynamic")
			Tension.SetGravityEnabled(entity, false)
			Tension.SetMass(entity, 2)
			Tension.AddImpulse(entity, 0, 4, 0)
			Tension.AddForce(entity, 120, 0, 0)
		end
	)");

	const Tension::Entity sensor = scene.CreateEntity("Sensor");
	const Tension::Entity wall = scene.CreateEntity("Wall");
	scene.SetTranslation(wall, {0.0f, 0.0f, 0.0f});
	scene.AddRigidBody(wall, Tension::BodyType::Static);
	Tension::BoxColliderComponent wallBox;
	wallBox.HalfExtents = {0.5f, 0.5f, 0.5f};
	scene.SetBoxCollider(wall, wallBox);
	Attach(scene, sensor, R"(
		function OnCreate()
			local id, x, y, z, nx, ny, nz, distance = Tension.Raycast(0, 3, 0, 0, -1, 0, 10)
			if id ~= nil then
				Tension.SetPosition(entity, distance, ny, 0)
			end
		end
	)");

	Step(scene, 1);

	CHECK(scene.GetLinearVelocity(pushed).y == doctest::Approx(2.0f).epsilon(0.05f));
	CHECK(scene.GetLinearVelocity(pushed).x == doctest::Approx(1.0f).epsilon(0.08f));
	CHECK(scene.GetTranslation(sensor).x == doctest::Approx(2.5f).epsilon(0.05f));
	CHECK(scene.GetTranslation(sensor).y == doctest::Approx(1.0f).epsilon(0.05f));
}

TEST_CASE("Script reports a floor collision and a bad chunk does not stop the scene")
{
	Tension::Scene scene;
	const Tension::Entity floor = scene.CreateEntity("Floor");
	scene.AddRigidBody(floor, Tension::BodyType::Static);
	Tension::BoxColliderComponent floorBox;
	floorBox.HalfExtents = {5.0f, 0.5f, 5.0f};
	floorBox.Restitution = 0.0f;
	scene.SetBoxCollider(floor, floorBox);

	const Tension::Entity box = scene.CreateEntity("Box");
	scene.SetTranslation(box, {0.0f, 4.0f, 0.0f});
	Tension::RigidBodyComponent body;
	body.RotationLocked = true;
	scene.AddComponent(box, body);
	Tension::BoxColliderComponent boxShape;
	boxShape.HalfExtents = {0.5f, 0.5f, 0.5f};
	boxShape.Restitution = 0.0f;
	scene.SetBoxCollider(box, boxShape);
	Attach(scene, box, R"(
		function OnUpdate(dt)
			local floor = Tension.FindEntity("Floor")
			if floor ~= nil and Tension.AreColliding(entity, floor) then
				Tension.SetTag(entity, "Hit")
			end
		end
	)");

	const Tension::Entity broken = scene.CreateEntity("Broken");
	Attach(scene, broken, "function OnCreate(");
	Step(scene, 1);
	CHECK_FALSE(scene.GetLastScriptError().empty());
	CHECK(scene.IsAlive(broken));

	Step(scene, 180);
	CHECK(scene.GetTag(box) == "Hit");
	CHECK(scene.GetTranslation(box).y > 0.7f);
	CHECK(scene.GetTranslation(box).y < 1.4f);
}

TEST_CASE("OnDestroy can spawn a replacement and setters round trip")
{
	Tension::Scene scene;
	const Tension::Entity host = scene.CreateEntity("Host");
	Attach(scene, host, R"(
		function OnDestroy()
			Tension.CreateEntity("Replacement")
		end
	)");
	scene.DestroyEntity(host);
	CHECK(scene.FindEntity("Replacement"));

	const Tension::Entity author = scene.CreateEntity("Author");
	Attach(scene, author, R"(
		function OnCreate()
			local created = Tension.CreateEntity("Round")
			Tension.SetPosition(created, 1, 2, 3)
			Tension.SetRotation(created, 0, 0.25, 0)
			Tension.SetScale(created, 2, 3, 4)
			Tension.AddRigidBody(created, "kinematic")
			Tension.SetMass(created, 4)
			Tension.SetLinearDamping(created, 0.2)
			Tension.SetAngularDamping(created, 0.3)
			Tension.SetGravityEnabled(created, false)
			Tension.SetRotationLocked(created, true)
			Tension.AddSphereCollider(created, 0.4)
			Tension.SetGravity(0, -2, 0)
			Tension.SetTag(created, "Rounded")
		end
		function OnUpdate(dt)
			local created = Tension.FindEntity("Rounded")
			if created ~= nil then
				Tension.RemoveSphereCollider(created)
				Tension.AddCapsuleCollider(created, 0.2, 1.0)
			end
		end
	)");

	Step(scene, 1);
	const Tension::Entity created = scene.FindEntity("Rounded");
	REQUIRE(created);
	CHECK(scene.GetTranslation(created).y == doctest::Approx(2.0f));
	CHECK(scene.GetScale(created).x == doctest::Approx(2.0f));
	CHECK(scene.GetRotationEuler(created).y == doctest::Approx(0.25f).epsilon(0.02f));
	CHECK(scene.GetBodyType(created) == Tension::BodyType::Kinematic);
	CHECK(scene.GetMass(created) == doctest::Approx(4.0f));
	CHECK(scene.TryGetComponent<Tension::RigidBodyComponent>(created)->LinearDamping == doctest::Approx(0.2f));
	CHECK(scene.TryGetComponent<Tension::RigidBodyComponent>(created)->AngularDamping == doctest::Approx(0.3f));
	CHECK_FALSE(scene.TryGetComponent<Tension::RigidBodyComponent>(created)->GravityEnabled);
	CHECK(scene.TryGetComponent<Tension::RigidBodyComponent>(created)->RotationLocked);
	CHECK(scene.HasComponent<Tension::SphereColliderComponent>(created));
	CHECK(scene.GetGravity().y == doctest::Approx(-2.0f));

	Step(scene, 1);
	CHECK_FALSE(scene.HasComponent<Tension::SphereColliderComponent>(created));
	CHECK(scene.HasComponent<Tension::CapsuleColliderComponent>(created));
	CHECK(scene.TryGetComponent<Tension::CapsuleColliderComponent>(created)->Radius == doctest::Approx(0.2f));
}

TEST_CASE("A prefab that spawns itself stops during the update")
{
	Tension::Scene scene;
	const Tension::Entity prefab = scene.CreatePrefab("Loop");
	Attach(scene, prefab, R"(
		function OnCreate()
			Tension.SpawnPrefab("Loop")
		end
	)");

	const Tension::Entity starter = scene.CreateEntity("Starter");
	Attach(scene, starter, R"(
		function OnCreate()
			Tension.SpawnPrefab("Loop")
		end
	)");

	scene.OnUpdate(Tension::Timestep(Tension::Scene::PhysicsStepSeconds));
	CHECK(scene.GetLastScriptError().find("Script creation stopped") != std::string::npos);
	CHECK(scene.GetEntityCount() > 100);
	CHECK(scene.GetEntityCount() < 5000);
}

TEST_CASE("SetScript attaches behavior that runs on the next create pass")
{
	Tension::Scene scene;
	const Tension::Entity entity = scene.CreateEntity("Late");
	scene.OnUpdate(Tension::Timestep(0.0f));
	scene.SetScript(entity, R"(
		function OnCreate()
			Tension.SetPosition(entity, 6, 0, 0)
		end
	)");
	scene.OnUpdate(Tension::Timestep(0.0f));
	CHECK(scene.GetTranslation(entity).x == doctest::Approx(6.0f));
}

TEST_CASE("Scripts read keyboard and mouse input from the host")
{
	Tension::Scene scene;
	const Tension::Entity player = scene.CreateEntity("Player");
	Attach(scene, player, R"(
		function OnUpdate(dt)
			local x, y, z = Tension.GetPosition(entity)
			if Tension.IsKeyDown("D") then x = x + 1 end
			if Tension.IsKeyPressed("space") then y = y + 10 end
			if Tension.IsMouseDown("Left") then z = z + 100 end
			local mx, my = Tension.GetMousePosition()
			Tension.SetPosition(entity, x, y, z + mx)
		end
	)");

	Tension::InputState input;
	scene.SetInput(&input);
	Step(scene, 1);
	input.SetKey(Tension::Key::D, true);
	input.SetKey(Tension::Key::Space, true);
	input.SetMousePosition({0.5f, 0.0f});
	Step(scene, 1);
	CHECK(scene.GetTranslation(player).x == doctest::Approx(1.0f));
	CHECK(scene.GetTranslation(player).y == doctest::Approx(10.0f));
	CHECK(scene.GetTranslation(player).z == doctest::Approx(0.5f));

	// The press is an edge: the next frame only sees the key held.
	input.BeginFrame();
	input.SetMouseButton(Tension::MouseButton::Left, true);
	Step(scene, 1);
	CHECK(scene.GetTranslation(player).x == doctest::Approx(2.0f));
	CHECK(scene.GetTranslation(player).y == doctest::Approx(10.0f));
	CHECK(scene.GetTranslation(player).z == doctest::Approx(101.0f));

	scene.SetInput(nullptr);
	Step(scene, 1);
	CHECK(scene.GetTranslation(player).x == doctest::Approx(2.0f));
}

TEST_CASE("Scripts request sounds, scenes, and quitting, and draw interface")
{
	Tension::Scene scene;
	scene.SetViewSize({640.0f, 480.0f});
	const Tension::Entity host = scene.CreateEntity("Host");
	Attach(scene, host, R"(
		function OnCreate()
			Tension.PlaySound("sfx/jump.wav", 0.25, true)
			Tension.PlaySound("sfx/land.wav")
			Tension.LoadScene("level2.tscene")
			Tension.Quit()
		end
		function OnUpdate(dt)
			local w, h = Tension.GetScreenSize()
			Tension.DrawText("Hi", w / 2, h / 2, 32, 1, 0, 0, 1, 0.5)
			Tension.DrawRect(0, 0, w, 10)
		end
	)");

	Step(scene, 1);
	const std::vector<Tension::SoundRequest> sounds = scene.TakeSoundRequests();
	REQUIRE(sounds.size() == 2);
	CHECK(sounds[0].Path == "sfx/jump.wav");
	CHECK(sounds[0].Volume == doctest::Approx(0.25f));
	CHECK(sounds[0].Loop);
	CHECK(sounds[1].Volume == doctest::Approx(1.0f));
	CHECK_FALSE(sounds[1].Loop);
	CHECK(scene.TakeSoundRequests().empty());
	CHECK(scene.TakeSceneRequest() == std::optional<std::string>("level2.tscene"));
	CHECK_FALSE(scene.TakeSceneRequest().has_value());
	CHECK(scene.IsQuitRequested());
	CHECK(scene.GetUiCommands().empty());

	Step(scene, 1);
	REQUIRE(scene.GetUiCommands().size() == 2);
	CHECK(scene.GetUiCommands()[0].Position.x == doctest::Approx(320.0f));
	CHECK(scene.GetUiCommands()[0].Color.g == doctest::Approx(0.0f));
	CHECK(scene.GetUiCommands()[1].Size.x == doctest::Approx(640.0f));
	CHECK(scene.GetUiCommands()[1].Color.a == doctest::Approx(1.0f));
	CHECK(scene.GetTime() > 0.0);

	// The list is rebuilt each update, and clearing the scene resets requests.
	Step(scene, 1);
	CHECK(scene.GetUiCommands().size() == 2);
	CHECK(scene.Clear());
	CHECK_FALSE(scene.IsQuitRequested());
	CHECK(scene.GetTime() == doctest::Approx(0.0));
}

TEST_CASE("print goes to the log and a failing OnUpdate stops with a traceback")
{
	struct Captured
	{
		std::vector<std::string> Lines;
	} captured;
	Tension::Log::SetSink([](Tension::LogLevel, Tension::LogChannel, std::string_view message, void* user)
						  { static_cast<Captured*>(user)->Lines.emplace_back(message); }, &captured);

	Tension::Scene scene;
	const Tension::Entity host = scene.CreateEntity("Host");
	scene.SetScript(host, R"(
		local count = 0
		function OnCreate()
			print("hello", 1, true, nil)
			Tension.Log("via", "Log", 2)
		end
		function OnUpdate(dt)
			count = count + 1
			Tension.SetPosition(entity, count, 0, 0)
			local broken = nil
			if count == 2 then
				return broken.field
			end
		end
	)");
	Step(scene, 4);
	Tension::Log::SetSink(nullptr, nullptr);

	const auto contains = [&](std::string_view text)
	{
		return std::any_of(captured.Lines.begin(), captured.Lines.end(),
						   [&](const std::string& line) { return line.find(text) != std::string::npos; });
	};
	CHECK(contains("hello\t1\ttrue\tnil"));
	CHECK(contains("via Log 2"));
	CHECK(contains("attempt to index"));
	CHECK(contains("stack traceback"));
	CHECK(contains("OnUpdate stopped"));
	// OnUpdate ran twice: the second call failed, and later frames did not call it again.
	CHECK(scene.GetTranslation(host).x == doctest::Approx(2.0f));
}
