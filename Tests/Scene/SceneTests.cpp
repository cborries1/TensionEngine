#include <doctest/doctest.h>

#include "Tension/Scene/Scene.h"

#include <cmath>

namespace
{

	void Step(Tension::Scene& scene, int frames)
	{
		for (int frame = 0; frame < frames; ++frame)
			scene.OnUpdate(Tension::Timestep(Tension::Scene::PhysicsStepSeconds));
	}

	bool Near(float value, float expected, float tolerance)
	{
		return std::fabs(value - expected) <= tolerance;
	}

} // namespace

TEST_CASE("Scene clear destroys entities and restores gravity")
{
	Tension::Scene scene;
	scene.SetGravity({1.0f, 2.0f, 3.0f});
	const Tension::Entity live = scene.CreateEntity("Live");
	const Tension::Entity prefab = scene.CreatePrefab("Crate");
	CHECK(scene.GetEntities().size() == 2);

	CHECK(scene.Clear());
	CHECK(scene.GetEntityCount() == 0);
	CHECK(scene.GetEntities().empty());
	CHECK_FALSE(scene.IsAlive(live));
	CHECK_FALSE(scene.IsAlive(prefab));
	CHECK(scene.GetGravity().x == doctest::Approx(0.0f));
	CHECK(scene.GetGravity().y == doctest::Approx(-9.81f));
	CHECK(scene.GetGravity().z == doctest::Approx(0.0f));
}

TEST_CASE("Scene reuses entity indexes and rejects stale ids")
{
	Tension::Scene scene;
	const Tension::Entity first = scene.CreateEntity("First");
	CHECK(scene.IsAlive(first));
	CHECK(scene.GetTag(first) == "First");
	CHECK(scene.HasComponent<Tension::TransformComponent>(first));
	CHECK(scene.GetEntityCount() == 1);

	scene.DestroyEntity(first);
	CHECK_FALSE(scene.IsAlive(first));
	CHECK(scene.GetEntityCount() == 0);
	scene.DestroyEntity(first);

	const Tension::Entity second = scene.CreateEntity("Second");
	CHECK(second.Index == first.Index);
	CHECK(second.Generation != first.Generation);
	CHECK(scene.IsAlive(second));
	CHECK_FALSE(scene.IsAlive(first));
	CHECK(scene.GetTag(first).empty());
}

TEST_CASE("Scene adds replaces and removes components")
{
	Tension::Scene scene;
	const Tension::Entity entity = scene.CreateEntity();

	Tension::RigidBodyComponent body;
	body.Mass = 4.0f;
	scene.AddComponent(entity, body);
	REQUIRE(scene.TryGetComponent<Tension::RigidBodyComponent>(entity) != nullptr);
	CHECK(scene.GetMass(entity) == doctest::Approx(4.0f));

	scene.AddComponent(entity, Tension::RigidBodyComponent{});
	CHECK(scene.GetMass(entity) == doctest::Approx(1.0f));

	scene.RemoveComponent<Tension::RigidBodyComponent>(entity);
	CHECK_FALSE(scene.HasComponent<Tension::RigidBodyComponent>(entity));
	CHECK(scene.TryGetComponent<Tension::RigidBodyComponent>(entity) == nullptr);
}

TEST_CASE("Transform matrix uses translation and euler radians")
{
	Tension::TransformComponent transform;
	transform.Translation = {2.0f, 3.0f, 4.0f};
	const Tension::Vector4 origin = transform.GetMatrix() * Tension::Vector4(0.0f, 0.0f, 0.0f, 1.0f);
	CHECK(origin.x == doctest::Approx(2.0f));
	CHECK(origin.y == doctest::Approx(3.0f));
	CHECK(origin.z == doctest::Approx(4.0f));

	transform.SetEulerRadians({0.0f, 0.5f, 0.0f});
	CHECK(transform.GetEulerRadians().y == doctest::Approx(0.5f).epsilon(0.01f));
	const Tension::Vector4 rotated = transform.GetMatrix() * Tension::Vector4(1.0f, 0.0f, 0.0f, 1.0f);
	CHECK_FALSE(Near(rotated.x, 3.0f, 0.01f));
}

TEST_CASE("Prefab stays put while a spawned copy falls")
{
	Tension::Scene scene;
	const Tension::Entity prefab = scene.CreatePrefab("Crate");
	scene.SetTranslation(prefab, {0.0f, 8.0f, 0.0f});
	scene.AddRigidBody(prefab, Tension::BodyType::Dynamic);
	Tension::BoxColliderComponent box;
	scene.SetBoxCollider(prefab, box);

	const Tension::Entity spawned = scene.SpawnPrefab("Crate");
	REQUIRE(spawned);
	CHECK_FALSE(scene.IsPrefab(spawned));
	CHECK(scene.IsPrefab(prefab));
	CHECK(scene.HasComponent<Tension::RigidBodyComponent>(spawned));
	CHECK(scene.FindEntity("Crate") == spawned);

	Step(scene, 60);

	CHECK(scene.GetTranslation(prefab).y == doctest::Approx(8.0f));
	CHECK(scene.GetTranslation(spawned).y < 4.0f);
}

TEST_CASE("Editing a transform component moves the rigid body")
{
	Tension::Scene scene;
	const Tension::Entity entity = scene.CreateEntity("Mover");
	Tension::RigidBodyComponent body;
	body.GravityEnabled = false;
	scene.AddComponent(entity, body);
	Step(scene, 1);

	Tension::TransformComponent* transform = scene.TryGetComponent<Tension::TransformComponent>(entity);
	REQUIRE(transform != nullptr);
	transform->Translation = {1.0f, 2.0f, 3.0f};
	Step(scene, 1);

	const Tension::Vector3 position = scene.GetTranslation(entity);
	CHECK(position.x == doctest::Approx(1.0f).epsilon(0.01f));
	CHECK(position.y == doctest::Approx(2.0f).epsilon(0.01f));
	CHECK(position.z == doctest::Approx(3.0f).epsilon(0.01f));
}

TEST_CASE("Scene body rests on a floor and authored mass reaches the solver")
{
	Tension::Scene scene;
	scene.SetGravity({0.0f, -9.81f, 0.0f});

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
	body.Mass = 2.0f;
	scene.AddComponent(box, body);
	Tension::BoxColliderComponent boxShape;
	boxShape.HalfExtents = {0.5f, 0.5f, 0.5f};
	boxShape.Restitution = 0.0f;
	scene.SetBoxCollider(box, boxShape);

	Step(scene, 180);

	const float y = scene.GetTranslation(box).y;
	CHECK(y > 0.7f);
	CHECK(y < 1.4f);
	CHECK(scene.AreColliding(box, floor));

	Tension::RigidBodyComponent* authored = scene.TryGetComponent<Tension::RigidBodyComponent>(box);
	REQUIRE(authored != nullptr);
	authored->Mass = 3.0f;
	scene.OnUpdate(Tension::Timestep(0.0f));
	scene.AddImpulse(box, {3.0f, 0.0f, 0.0f});
	CHECK(scene.GetLinearVelocity(box).x == doctest::Approx(1.0f).epsilon(0.05f));
}

TEST_CASE("Spawned entity copies the source and gravity can be changed")
{
	Tension::Scene scene;
	const Tension::Entity source = scene.CreateEntity("Source");
	scene.SetTranslation(source, {4.0f, 5.0f, 6.0f});
	scene.AddRigidBody(source, Tension::BodyType::Kinematic);

	const Tension::Entity copy = scene.SpawnEntity(source);
	CHECK(scene.GetTranslation(copy).x == doctest::Approx(4.0f));
	CHECK(scene.GetBodyType(copy) == Tension::BodyType::Kinematic);
	CHECK(copy != source);

	scene.SetGravity({0.0f, -2.0f, 0.0f});
	const Tension::Entity falling = scene.CreateEntity("Falling");
	scene.SetTranslation(falling, {0.0f, 10.0f, 0.0f});
	scene.AddRigidBody(falling, Tension::BodyType::Dynamic);
	Step(scene, 60);
	CHECK(scene.GetLinearVelocity(falling).y == doctest::Approx(-2.0f).epsilon(0.15f));
	CHECK(scene.GetGravity().y == doctest::Approx(-2.0f));
}
