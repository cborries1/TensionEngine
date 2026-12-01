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

TEST_CASE("Scene document round trips lights, materials, script names, and settings")
{
	Tension::Scene scene;
	const Tension::Entity lamp = scene.CreateEntity("Lamp");
	Tension::PointLightComponent point;
	point.Color = {1.0f, 0.5f, 0.25f};
	point.Intensity = 12.0f;
	point.Range = 7.5f;
	scene.AddComponent(lamp, point);

	const Tension::Entity torch = scene.CreateEntity("Torch");
	Tension::SpotLightComponent spot;
	spot.Intensity = 30.0f;
	spot.InnerAngle = 0.2f;
	spot.OuterAngle = 0.6f;
	scene.AddComponent(torch, spot);

	const Tension::Entity sun = scene.CreateEntity("Sun");
	Tension::DirectionalLightComponent directional;
	directional.CastShadows = false;
	scene.AddComponent(sun, directional);

	const Tension::Entity floor = scene.CreateEntity("Floor");
	Tension::MaterialComponent material;
	material.Name = "Tiles";
	material.BaseColorTexture = "textures/tiles.png";
	material.UvScale = 8.0f;
	material.Unlit = true;
	scene.AddComponent(floor, material);
	scene.SetScript(floor, "function OnCreate() end\n");
	scene.TryGetComponent<Tension::ScriptComponent>(floor)->Name = "scripts/floor.lua";

	Tension::SceneSettings settings;
	settings.Environment = "sky/studio.hdr";
	settings.EnvironmentIntensity = 0.5f;
	settings.EnvironmentRotation = 1.25f;
	settings.ShowSky = false;
	settings.BackgroundColor = {0.2f, 0.3f, 0.4f};
	settings.Shadows = false;
	settings.ShadowDistance = 40.0f;
	settings.ShadowSoftness = 3.0f;
	settings.Exposure = 0.8f;
	settings.Tonemap = Tension::ToneMapping::AgX;
	settings.Bloom = false;
	settings.BloomStrength = 0.1f;
	settings.AmbientOcclusion = false;
	settings.AmbientOcclusionRadius = 1.5f;
	settings.AmbientOcclusionIntensity = 2.5f;
	settings.AntiAliasing = false;
	settings.Vignette = 0.4f;
	scene.SetSettings(settings);

	std::string text;
	REQUIRE(Tension::SceneDocument::Write(scene, text).Ok);
	Tension::Scene loaded;
	const Tension::SceneDocumentResult read = Tension::SceneDocument::Read(loaded, text);
	INFO(read.Error);
	REQUIRE(read.Ok);

	const Tension::PointLightComponent* loadedPoint =
		loaded.TryGetComponent<Tension::PointLightComponent>(loaded.FindEntity("Lamp"));
	REQUIRE(loadedPoint != nullptr);
	CHECK(loadedPoint->Color.y == doctest::Approx(0.5f));
	CHECK(loadedPoint->Intensity == doctest::Approx(12.0f));
	CHECK(loadedPoint->Range == doctest::Approx(7.5f));
	const Tension::SpotLightComponent* loadedSpot =
		loaded.TryGetComponent<Tension::SpotLightComponent>(loaded.FindEntity("Torch"));
	REQUIRE(loadedSpot != nullptr);
	CHECK(loadedSpot->InnerAngle == doctest::Approx(0.2f));
	CHECK(loadedSpot->OuterAngle == doctest::Approx(0.6f));
	CHECK_FALSE(loaded.TryGetComponent<Tension::DirectionalLightComponent>(loaded.FindEntity("Sun"))->CastShadows);

	const Tension::Entity loadedFloor = loaded.FindEntity("Floor");
	const Tension::MaterialComponent* loadedMaterial = loaded.TryGetComponent<Tension::MaterialComponent>(loadedFloor);
	REQUIRE(loadedMaterial != nullptr);
	CHECK(loadedMaterial->Name == "Tiles");
	CHECK(loadedMaterial->BaseColorTexture == "textures/tiles.png");
	CHECK(loadedMaterial->UvScale == doctest::Approx(8.0f));
	CHECK(loadedMaterial->Unlit);
	CHECK(loaded.TryGetComponent<Tension::ScriptComponent>(loadedFloor)->Name == "scripts/floor.lua");

	const Tension::SceneSettings& loadedSettings = loaded.GetSettings();
	CHECK(loadedSettings.Environment == "sky/studio.hdr");
	CHECK(loadedSettings.EnvironmentIntensity == doctest::Approx(0.5f));
	CHECK(loadedSettings.EnvironmentRotation == doctest::Approx(1.25f));
	CHECK_FALSE(loadedSettings.ShowSky);
	CHECK(loadedSettings.BackgroundColor.z == doctest::Approx(0.4f));
	CHECK_FALSE(loadedSettings.Shadows);
	CHECK(loadedSettings.ShadowDistance == doctest::Approx(40.0f));
	CHECK(loadedSettings.ShadowSoftness == doctest::Approx(3.0f));
	CHECK(loadedSettings.Exposure == doctest::Approx(0.8f));
	CHECK(loadedSettings.Tonemap == Tension::ToneMapping::AgX);
	CHECK_FALSE(loadedSettings.Bloom);
	CHECK(loadedSettings.BloomStrength == doctest::Approx(0.1f));
	CHECK_FALSE(loadedSettings.AmbientOcclusion);
	CHECK(loadedSettings.AmbientOcclusionRadius == doctest::Approx(1.5f));
	CHECK(loadedSettings.AmbientOcclusionIntensity == doctest::Approx(2.5f));
	CHECK_FALSE(loadedSettings.AntiAliasing);
	CHECK(loadedSettings.Vignette == doctest::Approx(0.4f));

	// A default scene writes no setting lines.
	Tension::Scene plain;
	std::string plainText;
	REQUIRE(Tension::SceneDocument::Write(plain, plainText).Ok);
	CHECK(plainText.find("setting") == std::string::npos);
}

TEST_CASE("Scene document reads older files and rejects bad settings")
{
	// A light line without the shadow flag, from before shadows could be turned off per light.
	const char* older =
		"tension-scene 1\ngravity 0 -9.81 0\nexposure 1\nentity\ntag \"Sun\"\nlight 1 1 1 2\nend-entity\n";
	Tension::Scene scene;
	const Tension::SceneDocumentResult read = Tension::SceneDocument::Read(scene, older);
	INFO(read.Error);
	REQUIRE(read.Ok);
	const Tension::DirectionalLightComponent* light =
		scene.TryGetComponent<Tension::DirectionalLightComponent>(scene.FindEntity("Sun"));
	REQUIRE(light != nullptr);
	CHECK(light->Intensity == doctest::Approx(2.0f));
	CHECK(light->CastShadows);

	Tension::Scene rejected;
	CHECK_FALSE(Tension::SceneDocument::Read(rejected, "tension-scene 1\nsetting wobble 1\n").Ok);
	CHECK_FALSE(Tension::SceneDocument::Read(rejected, "tension-scene 1\nsetting tonemap filmic\n").Ok);
	CHECK_FALSE(Tension::SceneDocument::Read(rejected, "tension-scene 1\nsetting bloom-strength -1\n").Ok);
	CHECK_FALSE(Tension::SceneDocument::Read(rejected, "tension-scene 1\nsetting background 1 2\n").Ok);

	Tension::SceneSettings settings;
	std::string error;
	CHECK(Tension::SceneDocument::ApplySetting({"setting", "ao", "0"}, settings, error));
	CHECK_FALSE(settings.AmbientOcclusion);
	CHECK(Tension::SceneDocument::ApplySetting({"setting", "background", "0.1", "0.2", "0.3"}, settings, error));
	CHECK(settings.BackgroundColor.y == doctest::Approx(0.2f));
	CHECK_FALSE(Tension::SceneDocument::ApplySetting({"setting", "ao"}, settings, error));
}
