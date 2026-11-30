#include <doctest/doctest.h>

#include "Tension/Scene/Scene.h"

#include <cmath>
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
