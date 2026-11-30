#include <doctest/doctest.h>

#include "Tension/Scene/SceneDocument.h"
#include "Tension/Scene/SceneView.h"

#include <filesystem>

TEST_CASE("Play camera and directional light come from the scene")
{
	Tension::Scene scene;
	Tension::Camera camera;
	CHECK_FALSE(Tension::MakePlayCamera(scene, 16.0f / 9.0f, camera));

	const Tension::DirectionalLight fallback = Tension::SceneDirectionalLight(scene);
	CHECK(fallback.Direction.x == doctest::Approx(-0.3f));
	CHECK(fallback.Direction.y == doctest::Approx(-1.0f));
	CHECK(fallback.Intensity == doctest::Approx(1.0f));

	const Tension::Entity prefab = scene.CreatePrefab("Hidden");
	scene.AddComponent(prefab, Tension::CameraComponent{});
	CHECK_FALSE(Tension::MakePlayCamera(scene, 1.0f, camera));

	const Tension::Entity wide = scene.CreateEntity("Wide");
	Tension::CameraComponent wideCamera;
	wideCamera.FieldOfView = 0.5f;
	wideCamera.Primary = false;
	scene.AddComponent(wide, wideCamera);
	scene.SetTranslation(wide, {3.0f, 0.0f, 0.0f});

	const Tension::Entity close = scene.CreateEntity("Close");
	Tension::CameraComponent closeCamera;
	closeCamera.FieldOfView = 1.0f;
	closeCamera.Primary = true;
	scene.AddComponent(close, closeCamera);
	scene.SetTranslation(close, {0.0f, 4.0f, 0.0f});

	REQUIRE(Tension::MakePlayCamera(scene, 2.0f, camera));
	CHECK(camera.Position().y == doctest::Approx(4.0f));
	CHECK(camera.FovY() == doctest::Approx(1.0f));

	closeCamera.Primary = false;
	scene.AddComponent(close, closeCamera);
	REQUIRE(Tension::MakePlayCamera(scene, 2.0f, camera));
	CHECK(camera.Position().x == doctest::Approx(3.0f));

	const Tension::Entity sun = scene.CreateEntity("Sun");
	scene.AddComponent(sun, Tension::DirectionalLightComponent{});
	const Tension::DirectionalLight lit = Tension::SceneDirectionalLight(scene);
	CHECK(lit.Direction.z == doctest::Approx(-1.0f).epsilon(1.0e-4));
	CHECK(lit.Intensity == doctest::Approx(1.0f));

	Tension::DirectionalLightComponent colored;
	colored.Color = {0.2f, 0.4f, 0.6f};
	colored.Intensity = 2.0f;
	scene.AddComponent(sun, colored);
	const Tension::DirectionalLight warm = Tension::SceneDirectionalLight(scene);
	CHECK(warm.Color.y == doctest::Approx(0.4f));
	CHECK(warm.Intensity == doctest::Approx(2.0f));

	std::string text;
	const Tension::SceneDocumentResult written = Tension::SceneDocument::Write(scene, text);
	CHECK(written.Ok);
	Tension::Scene loaded;
	const Tension::SceneDocumentResult read = Tension::SceneDocument::Read(loaded, text);
	CHECK(read.Ok);
	const Tension::Entity loadedClose = loaded.FindEntity("Close");
	REQUIRE(loadedClose);
	const Tension::CameraComponent* stored = loaded.TryGetComponent<Tension::CameraComponent>(loadedClose);
	REQUIRE(stored != nullptr);
	CHECK_FALSE(stored->Primary);
	CHECK(stored->FieldOfView == doctest::Approx(1.0f));
	const Tension::Entity loadedSun = loaded.FindEntity("Sun");
	REQUIRE(loadedSun);
	const Tension::DirectionalLightComponent* loadedLight =
		loaded.TryGetComponent<Tension::DirectionalLightComponent>(loadedSun);
	REQUIRE(loadedLight != nullptr);
	CHECK(loadedLight->Intensity == doctest::Approx(2.0f));
	CHECK(Tension::SceneDirectionalLight(loaded).Color.z == doctest::Approx(0.6f));
}
