#include <doctest/doctest.h>

#include "Tension/Scene/SceneDocument.h"

#include <filesystem>

namespace
{

	void Step(Tension::Scene& scene, int frames)
	{
		for (int frame = 0; frame < frames; ++frame)
			scene.OnUpdate(Tension::Timestep(Tension::Scene::PhysicsStepSeconds));
	}

} // namespace

TEST_CASE("Scene document round trips entities components and scripts")
{
	Tension::Scene scene;
	scene.SetGravity({0.0f, -2.0f, 0.0f});

	const Tension::Entity prefab = scene.CreatePrefab("Crate");
	scene.SetTag(prefab, "Crate Template");
	scene.SetTranslation(prefab, {1.0f, 8.0f, 0.0f});
	scene.AddRigidBody(prefab, Tension::BodyType::Dynamic);
	Tension::BoxColliderComponent prefabBox;
	prefabBox.HalfExtents = {0.5f, 0.5f, 0.5f};
	scene.SetBoxCollider(prefab, prefabBox);
	Tension::MeshComponent prefabMesh;
	prefabMesh.AssetPath = "models/crate.glb";
	scene.AddComponent(prefab, prefabMesh);

	const Tension::Entity drop = scene.CreateEntity("Drop");
	scene.SetTranslation(drop, {0.0f, 4.0f, 0.0f});
	scene.SetRotationEuler(drop, {0.0f, 0.5f, 0.0f});
	scene.SetScale(drop, {2.0f, 2.0f, 2.0f});
	Tension::RigidBodyComponent body;
	body.Type = Tension::BodyType::Dynamic;
	body.Mass = 2.5f;
	body.LinearDamping = 0.1f;
	body.GravityEnabled = true;
	body.RotationLocked = true;
	scene.AddComponent(drop, body);
	scene.SetLinearVelocity(drop, {4.0f, -1.0f, 3.0f});
	Tension::SphereColliderComponent sphere;
	sphere.Radius = 0.4f;
	sphere.Offset = {0.0f, 0.2f, 0.0f};
	sphere.Friction = 0.2f;
	sphere.Restitution = 0.1f;
	scene.SetSphereCollider(drop, sphere);
	const std::string source = "function OnUpdate(dt)\n  -- end-entity \"quoted\"\nend\n";
	scene.SetScript(drop, source);
	Tension::MaterialComponent material;
	material.Name = "Red Paint";
	material.BaseColorFactor = {0.8f, 0.1f, 0.1f, 1.0f};
	material.MetallicFactor = 0.0f;
	material.RoughnessFactor = 0.4f;
	material.EmissiveFactor = {0.2f, 0.0f, 0.0f};
	scene.AddComponent(drop, material);
	Tension::MeshComponent mesh;
	mesh.AssetPath = "models/my crate.glb";
	scene.AddComponent(drop, mesh);

	const Tension::Entity capsule = scene.CreateEntity("Bumper");
	scene.AddRigidBody(capsule, Tension::BodyType::Static);
	Tension::CapsuleColliderComponent capsuleShape;
	capsuleShape.Radius = 0.3f;
	capsuleShape.Height = 1.2f;
	capsuleShape.IsTrigger = true;
	scene.SetCapsuleCollider(capsule, capsuleShape);

	std::string text;
	const Tension::SceneDocumentResult written = Tension::SceneDocument::Write(scene, text);
	REQUIRE(written.Ok);

	Tension::Scene loaded;
	const Tension::Entity previous = loaded.CreateEntity("Keep");
	const Tension::SceneDocumentResult broken = Tension::SceneDocument::Read(loaded, "not a scene");
	CHECK_FALSE(broken.Ok);
	CHECK(loaded.IsAlive(previous));

	const Tension::SceneDocumentResult read = Tension::SceneDocument::Read(loaded, text);
	REQUIRE(read.Ok);
	CHECK_FALSE(loaded.IsAlive(previous));
	CHECK(loaded.GetGravity().y == doctest::Approx(-2.0f));
	CHECK(loaded.GetEntityCount() == 3);

	const Tension::Entity loadedPrefab = loaded.FindPrefab("Crate");
	REQUIRE(loadedPrefab);
	CHECK(loaded.GetTag(loadedPrefab) == "Crate Template");
	CHECK(loaded.GetTranslation(loadedPrefab).y == doctest::Approx(8.0f));
	CHECK(loaded.HasComponent<Tension::MeshComponent>(loadedPrefab));
	CHECK(loaded.TryGetComponent<Tension::MeshComponent>(loadedPrefab)->AssetPath == "models/crate.glb");

	const Tension::Entity loadedDrop = loaded.FindEntity("Drop");
	REQUIRE(loadedDrop);
	CHECK(loaded.GetTranslation(loadedDrop).y == doctest::Approx(4.0f));
	CHECK(loaded.GetRotationEuler(loadedDrop).y == doctest::Approx(0.5f).epsilon(0.01f));
	CHECK(loaded.GetScale(loadedDrop).x == doctest::Approx(2.0f));
	CHECK(loaded.GetMass(loadedDrop) == doctest::Approx(2.5f));
	CHECK(loaded.GetBodyType(loadedDrop) == Tension::BodyType::Dynamic);
	const Tension::RigidBodyComponent* loadedBody = loaded.TryGetComponent<Tension::RigidBodyComponent>(loadedDrop);
	REQUIRE(loadedBody != nullptr);
	CHECK(loadedBody->RotationLocked);
	CHECK(loadedBody->LinearDamping == doctest::Approx(0.1f));
	CHECK(loadedBody->LinearVelocity.x == doctest::Approx(4.0f));
	CHECK(loadedBody->LinearVelocity.y == doctest::Approx(-1.0f));
	CHECK(loadedBody->LinearVelocity.z == doctest::Approx(3.0f));
	const Tension::SphereColliderComponent* loadedSphere =
		loaded.TryGetComponent<Tension::SphereColliderComponent>(loadedDrop);
	REQUIRE(loadedSphere != nullptr);
	CHECK(loadedSphere->Radius == doctest::Approx(0.4f));
	CHECK(loadedSphere->Offset.y == doctest::Approx(0.2f));
	CHECK(loadedSphere->Friction == doctest::Approx(0.2f));
	const Tension::ScriptComponent* script = loaded.TryGetComponent<Tension::ScriptComponent>(loadedDrop);
	REQUIRE(script != nullptr);
	CHECK(script->Source == source);
	const Tension::MaterialComponent* loadedMaterial = loaded.TryGetComponent<Tension::MaterialComponent>(loadedDrop);
	REQUIRE(loadedMaterial != nullptr);
	CHECK(loadedMaterial->Name == "Red Paint");
	CHECK(loadedMaterial->BaseColorFactor.x == doctest::Approx(0.8f));
	CHECK(loadedMaterial->RoughnessFactor == doctest::Approx(0.4f));
	CHECK(loaded.TryGetComponent<Tension::MeshComponent>(loadedDrop)->AssetPath == "models/my crate.glb");

	const Tension::Entity loadedCapsule = loaded.FindEntity("Bumper");
	REQUIRE(loadedCapsule);
	CHECK(loaded.GetBodyType(loadedCapsule) == Tension::BodyType::Static);
	const Tension::CapsuleColliderComponent* loadedCapsuleShape =
		loaded.TryGetComponent<Tension::CapsuleColliderComponent>(loadedCapsule);
	REQUIRE(loadedCapsuleShape != nullptr);
	CHECK(loadedCapsuleShape->Height == doctest::Approx(1.2f));
	CHECK(loadedCapsuleShape->IsTrigger);

	const Tension::Entity spawned = loaded.SpawnPrefab("Crate");
	REQUIRE(spawned);
	CHECK(loaded.TryGetComponent<Tension::MeshComponent>(spawned)->AssetPath == "models/crate.glb");

	Step(loaded, 120);
	CHECK(loaded.GetTranslation(loadedPrefab).y == doctest::Approx(8.0f));
	CHECK(loaded.GetTranslation(loadedDrop).y < 3.0f);
}

TEST_CASE("Scene document file load replaces the scene")
{
	const std::filesystem::path path = std::filesystem::temp_directory_path() / "tension-scene-document.tscene";
	Tension::Scene scene;
	const Tension::Entity drop = scene.CreateEntity("Drop");
	scene.SetTranslation(drop, {0.0f, 4.0f, 0.0f});
	scene.AddRigidBody(drop, Tension::BodyType::Dynamic);
	Tension::BoxColliderComponent box;
	scene.SetBoxCollider(drop, box);
	scene.SetScript(drop, "function OnCreate()\nend\n");

	const Tension::SceneDocumentResult saved = Tension::SceneDocument::Save(scene, path);
	REQUIRE(saved.Ok);

	Tension::Scene loaded;
	loaded.CreateEntity("Old");
	const Tension::SceneDocumentResult read = Tension::SceneDocument::Load(loaded, path);
	REQUIRE(read.Ok);
	CHECK_FALSE(loaded.FindEntity("Old"));
	const Tension::Entity loadedDrop = loaded.FindEntity("Drop");
	REQUIRE(loadedDrop);
	CHECK(loaded.GetTranslation(loadedDrop).y == doctest::Approx(4.0f));
	CHECK(loaded.HasComponent<Tension::ScriptComponent>(loadedDrop));
	CHECK(loaded.HasComponent<Tension::BoxColliderComponent>(loadedDrop));

	const Tension::SceneDocumentResult missing = Tension::SceneDocument::Load(loaded, path.string() + ".missing");
	CHECK_FALSE(missing.Ok);
	CHECK(loaded.FindEntity("Drop"));
}
