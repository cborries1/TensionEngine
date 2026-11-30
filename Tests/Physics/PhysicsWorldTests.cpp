#include <doctest/doctest.h>

#include "Tension/Physics/PhysicsWorld.h"

#include <cmath>

namespace
{

	void Step(Tension::PhysicsWorld& world, int frames)
	{
		for (int frame = 0; frame < frames; ++frame)
			world.Step(Tension::PhysicsWorld::StepSeconds);
	}

	Tension::PhysicsBody MakeBody(Tension::PhysicsWorld& world, Tension::Vector3 position, Tension::BodyType type,
								  bool gravity, Tension::Vector3 linearVelocity = {})
	{
		Tension::TransformComponent transform;
		transform.Translation = position;
		Tension::RigidBodyComponent body;
		body.Type = type;
		body.GravityEnabled = gravity;
		body.LinearDamping = 0.0f;
		body.AngularDamping = 0.0f;
		body.LinearVelocity = linearVelocity;
		return world.CreateBody(transform, body);
	}

	void AddBox(Tension::PhysicsWorld& world, Tension::PhysicsBody body, Tension::Vector3 halfExtents,
				float restitution, bool trigger = false)
	{
		Tension::BoxColliderComponent box;
		box.HalfExtents = halfExtents;
		box.Restitution = restitution;
		box.Friction = 0.6f;
		box.IsTrigger = trigger;
		world.SetColliders(body, &box, nullptr, nullptr, Tension::Vector3(1.0f));
	}

} // namespace

TEST_CASE("Dynamic body falls under gravity")
{
	Tension::PhysicsWorld world;
	CHECK(world.GetGravity().y == doctest::Approx(-9.81f));

	const Tension::PhysicsBody body = MakeBody(world, {0.0f, 10.0f, 0.0f}, Tension::BodyType::Dynamic, true);
	Step(world, 60);

	const Tension::Vector3 velocity = world.GetLinearVelocity(body);
	const Tension::Vector3 position = world.GetTransform(body).Translation;
	CHECK(velocity.y == doctest::Approx(-9.81f).epsilon(0.05f));
	CHECK(position.y < 6.0f);
	CHECK(position.y > 4.0f);
	CHECK(position.x == doctest::Approx(0.0f).epsilon(0.001f));
	CHECK(position.z == doctest::Approx(0.0f).epsilon(0.001f));
}

TEST_CASE("Static body stays and kinematic body follows velocity")
{
	Tension::PhysicsWorld world;
	const Tension::PhysicsBody ground = MakeBody(world, {3.0f, 4.0f, 5.0f}, Tension::BodyType::Static, true);
	const Tension::PhysicsBody platform =
		MakeBody(world, {0.0f, 2.0f, 0.0f}, Tension::BodyType::Kinematic, true, {2.0f, 0.0f, 0.0f});

	Step(world, 60);

	const Tension::Vector3 groundPosition = world.GetTransform(ground).Translation;
	CHECK(groundPosition.x == doctest::Approx(3.0f));
	CHECK(groundPosition.y == doctest::Approx(4.0f));
	CHECK(groundPosition.z == doctest::Approx(5.0f));

	const Tension::Vector3 platformPosition = world.GetTransform(platform).Translation;
	CHECK(platformPosition.x == doctest::Approx(2.0f).epsilon(0.05f));
	CHECK(platformPosition.y == doctest::Approx(2.0f).epsilon(0.05f));
}

TEST_CASE("Dynamic box rests on a static floor")
{
	Tension::PhysicsWorld world;
	const Tension::PhysicsBody floor = MakeBody(world, {0.0f, 0.0f, 0.0f}, Tension::BodyType::Static, false);
	AddBox(world, floor, {5.0f, 0.5f, 5.0f}, 0.0f);

	Tension::RigidBodyComponent falling;
	falling.GravityEnabled = true;
	falling.LinearDamping = 0.0f;
	falling.AngularDamping = 0.0f;
	falling.RotationLocked = true;
	Tension::TransformComponent transform;
	transform.Translation = {0.0f, 4.0f, 0.0f};
	const Tension::PhysicsBody box = world.CreateBody(transform, falling);
	AddBox(world, box, {0.5f, 0.5f, 0.5f}, 0.0f);

	Step(world, 180);

	const float y = world.GetTransform(box).Translation.y;
	CHECK(y > 0.7f);
	CHECK(y < 1.4f);
	CHECK(std::fabs(world.GetLinearVelocity(box).y) < 0.75f);
	CHECK(world.AreOverlapping(box, floor));
}

TEST_CASE("Sphere and capsule shapes fall")
{
	Tension::PhysicsWorld world;
	const Tension::PhysicsBody sphere = MakeBody(world, {0.0f, 5.0f, 0.0f}, Tension::BodyType::Dynamic, true);
	Tension::SphereColliderComponent sphereShape;
	sphereShape.Radius = 0.4f;
	world.SetColliders(sphere, nullptr, &sphereShape, nullptr, Tension::Vector3(1.0f));

	const Tension::PhysicsBody capsule = MakeBody(world, {2.0f, 5.0f, 0.0f}, Tension::BodyType::Dynamic, true);
	Tension::CapsuleColliderComponent capsuleShape;
	capsuleShape.Radius = 0.3f;
	capsuleShape.Height = 0.8f;
	world.SetColliders(capsule, nullptr, nullptr, &capsuleShape, Tension::Vector3(1.0f));

	Step(world, 30);

	CHECK(world.GetTransform(sphere).Translation.y < 4.0f);
	CHECK(world.GetTransform(capsule).Translation.y < 4.0f);
}

TEST_CASE("Raycast hits the closest box and misses an empty ray")
{
	Tension::PhysicsWorld world;
	const Tension::PhysicsBody box = MakeBody(world, {0.0f, 0.0f, 0.0f}, Tension::BodyType::Static, false);
	AddBox(world, box, {0.5f, 0.5f, 0.5f}, 0.0f);

	const std::optional<Tension::PhysicsRaycastHit> hit = world.Raycast({0.0f, 3.0f, 0.0f}, {0.0f, -1.0f, 0.0f}, 10.0f);
	REQUIRE(hit.has_value());
	CHECK(hit->Body == box);
	CHECK(hit->Distance == doctest::Approx(2.5f).epsilon(0.02f));
	CHECK(hit->Normal.y == doctest::Approx(1.0f).epsilon(0.05f));
	CHECK(hit->Point.y == doctest::Approx(0.5f).epsilon(0.02f));

	CHECK_FALSE(world.Raycast({0.0f, 3.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, 4.0f).has_value());
	CHECK_FALSE(world.Raycast({0.0f, 3.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, 4.0f).has_value());
}

TEST_CASE("Scaled box changes the raycast hit")
{
	Tension::PhysicsWorld world;
	const Tension::PhysicsBody box = MakeBody(world, {0.0f, 0.0f, 0.0f}, Tension::BodyType::Static, false);
	Tension::BoxColliderComponent shape;
	shape.HalfExtents = {0.5f, 0.5f, 0.5f};
	world.SetColliders(box, &shape, nullptr, nullptr, {2.0f, 2.0f, 2.0f});

	const std::optional<Tension::PhysicsRaycastHit> hit = world.Raycast({0.0f, 5.0f, 0.0f}, {0.0f, -1.0f, 0.0f}, 10.0f);
	REQUIRE(hit.has_value());
	CHECK(hit->Distance == doctest::Approx(4.0f).epsilon(0.02f));
}

TEST_CASE("Impulse and force change linear velocity")
{
	Tension::PhysicsWorld world;
	const Tension::PhysicsBody body = MakeBody(world, {}, Tension::BodyType::Dynamic, false);
	world.SetMass(body, 2.0f);
	world.AddImpulse(body, {0.0f, 4.0f, 0.0f});
	CHECK(world.GetLinearVelocity(body).y == doctest::Approx(2.0f));

	world.SetMass(body, 1.0f);
	world.AddForce(body, {60.0f, 0.0f, 0.0f});
	world.Step(Tension::PhysicsWorld::StepSeconds);
	CHECK(world.GetLinearVelocity(body).x == doctest::Approx(1.0f).epsilon(0.05f));
	CHECK(world.GetLinearVelocity(body).y == doctest::Approx(2.0f).epsilon(0.05f));
}

TEST_CASE("Trigger overlap is reported and does not push the other body")
{
	Tension::PhysicsWorld world;
	const Tension::PhysicsBody volume = MakeBody(world, {}, Tension::BodyType::Static, false);
	AddBox(world, volume, {1.0f, 1.0f, 1.0f}, 0.0f, true);

	const Tension::PhysicsBody visitor = MakeBody(world, {}, Tension::BodyType::Dynamic, false);
	AddBox(world, visitor, {0.25f, 0.25f, 0.25f}, 0.0f);

	world.Step(Tension::PhysicsWorld::StepSeconds);
	CHECK(world.IsTriggerOverlapping(volume, visitor));
	CHECK(world.GetTransform(visitor).Translation.y == doctest::Approx(0.0f).epsilon(0.05f));

	Tension::TransformComponent moved;
	moved.Translation = {0.0f, 10.0f, 0.0f};
	world.SetTransform(visitor, moved);
	world.Step(Tension::PhysicsWorld::StepSeconds);
	CHECK_FALSE(world.IsTriggerOverlapping(volume, visitor));
}

TEST_CASE("Destroyed body no longer blocks a ray")
{
	Tension::PhysicsWorld world;
	const Tension::PhysicsBody box = MakeBody(world, {}, Tension::BodyType::Static, false);
	AddBox(world, box, {0.5f, 0.5f, 0.5f}, 0.0f);
	REQUIRE(world.Raycast({0.0f, 2.0f, 0.0f}, {0.0f, -1.0f, 0.0f}, 4.0f).has_value());

	world.DestroyBody(box);
	CHECK_FALSE(world.IsAlive(box));
	CHECK_FALSE(world.Raycast({0.0f, 2.0f, 0.0f}, {0.0f, -1.0f, 0.0f}, 4.0f).has_value());
	world.DestroyBody(box);
	CHECK_FALSE(world.IsAlive(box));
}
