#include <doctest/doctest.h>

#include "Tension/Renderer/Mesh.h"
#include "Tension/Renderer/MeshLibrary.h"
#include "Tension/Renderer/Readback.h"
#include "Tension/Renderer/TextureLibrary.h"
#include "Tension/Scene/SceneDocument.h"
#include "Tension/Scene/SceneView.h"

#include <cstdint>
#include <filesystem>
#include <vector>

namespace
{

	void WriteTestPng(const std::filesystem::path& path)
	{
		Tension::Image image = Tension::Image::AllocateRgba8(2, 2);
		for (int y = 0; y < 2; ++y)
		{
			for (int x = 0; x < 2; ++x)
				image.StoreRgba8(x, y, static_cast<std::uint8_t>(x * 255), static_cast<std::uint8_t>(y * 255), 128,
								 255);
		}
		std::string error;
		REQUIRE(Tension::WritePng(image, path, error));
	}

} // namespace

TEST_CASE("Play camera and the sun come from the scene")
{
	Tension::Scene scene;
	Tension::Camera camera;
	CHECK_FALSE(Tension::MakePlayCamera(scene, 16.0f / 9.0f, camera));

	bool hasSun = true;
	const Tension::RenderSun fallback = Tension::SceneSun(scene, hasSun);
	CHECK_FALSE(hasSun);
	CHECK(fallback.Direction.y < 0.0f);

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
	const Tension::RenderSun lit = Tension::SceneSun(scene, hasSun);
	CHECK(hasSun);
	CHECK(lit.Direction.z == doctest::Approx(-1.0f).epsilon(1.0e-4));
	CHECK(lit.Intensity == doctest::Approx(Tension::DirectionalLightComponent{}.Intensity));

	Tension::DirectionalLightComponent colored;
	colored.Color = {0.2f, 0.4f, 0.6f};
	colored.Intensity = 2.0f;
	colored.CastShadows = false;
	scene.AddComponent(sun, colored);
	const Tension::RenderSun warm = Tension::SceneSun(scene, hasSun);
	CHECK(warm.Color.y == doctest::Approx(0.4f));
	CHECK(warm.Intensity == doctest::Approx(2.0f));
	CHECK_FALSE(warm.CastShadows);

	std::string text;
	REQUIRE(Tension::SceneDocument::Write(scene, text).Ok);
	Tension::Scene loaded;
	REQUIRE(Tension::SceneDocument::Read(loaded, text).Ok);
	const Tension::CameraComponent* stored =
		loaded.TryGetComponent<Tension::CameraComponent>(loaded.FindEntity("Close"));
	REQUIRE(stored != nullptr);
	CHECK_FALSE(stored->Primary);
	CHECK(stored->FieldOfView == doctest::Approx(1.0f));
	const Tension::RenderSun loadedSun = Tension::SceneSun(loaded, hasSun);
	CHECK(loadedSun.Color.z == doctest::Approx(0.6f));
	CHECK_FALSE(loadedSun.CastShadows);
}

TEST_CASE("A render scene holds shapes, materials, lights, selection, and settings")
{
	const std::filesystem::path directory = std::filesystem::temp_directory_path() / "tension-render-scene";
	std::filesystem::remove_all(directory);
	WriteTestPng(directory / "paint.png");

	Tension::Scene scene;
	const Tension::Entity box = scene.CreateEntity("Box");
	scene.AddComponent(box, Tension::PrimitiveComponent{});
	scene.SetTranslation(box, {1.0f, 2.0f, 3.0f});
	Tension::MaterialComponent material;
	material.BaseColorFactor = {0.1f, 0.2f, 0.3f, 1.0f};
	material.RoughnessFactor = 0.25f;
	material.EmissiveFactor = {0.0f, 4.0f, 0.0f};
	material.BaseColorTexture = "paint.png";
	material.UvScale = 3.0f;
	scene.AddComponent(box, material);

	const Tension::Entity child = scene.CreateEntity("Child");
	scene.AddComponent(child, Tension::PrimitiveComponent{Tension::PrimitiveShape::Sphere, {1.0f, 1.0f, 1.0f}});
	REQUIRE(scene.SetParent(child, box));

	const Tension::Entity hidden = scene.CreatePrefab("Template");
	scene.AddComponent(hidden, Tension::PrimitiveComponent{});

	const Tension::Entity lamp = scene.CreateEntity("Lamp");
	Tension::PointLightComponent point;
	point.Color = {1.0f, 0.5f, 0.25f};
	point.Range = 6.0f;
	scene.AddComponent(lamp, point);
	scene.SetTranslation(lamp, {0.0f, 3.0f, 0.0f});

	const Tension::Entity torch = scene.CreateEntity("Torch");
	Tension::SpotLightComponent spot;
	spot.InnerAngle = 0.8f;
	spot.OuterAngle = 0.4f;
	scene.AddComponent(torch, spot);

	Tension::SceneSettings settings;
	settings.Exposure = 1.5f;
	settings.Tonemap = Tension::ToneMapping::None;
	settings.Shadows = false;
	settings.ShowSky = false;
	settings.BackgroundColor = {0.5f, 0.0f, 0.0f};
	scene.SetSettings(settings);

	Tension::MeshLibrary meshes;
	Tension::TextureLibrary textures;
	Tension::EnvironmentLibrary environments;
	Tension::SceneAssets assets;
	assets.Meshes = &meshes;
	assets.Textures = &textures;
	assets.Environments = &environments;
	assets.AssetRoot = directory;

	std::string error;
	const Tension::RenderScene render =
		Tension::BuildRenderScene(scene, assets, Tension::DefaultSceneCamera(16.0f / 9.0f), box, error);
	CHECK(error.empty());
	REQUIRE(render.Items.size() == 2);
	CHECK(render.Items[0].Transform[3].y == doctest::Approx(2.0f));
	CHECK(render.Items[0].Selected);
	CHECK(render.Items[1].Selected);
	REQUIRE(render.Items[0].HasOverride);
	CHECK(render.Items[0].Override.BaseColor.z == doctest::Approx(0.3f));
	CHECK(render.Items[0].Override.Roughness == doctest::Approx(0.25f));
	CHECK(render.Items[0].Override.Emissive.y == doctest::Approx(4.0f));
	CHECK(render.Items[0].Override.UvScale == doctest::Approx(3.0f));
	REQUIRE(render.Items[0].Override.BaseColorTexture != nullptr);
	CHECK(render.Items[0].Override.BaseColorTexture->Pixels.Base().Width() == 2);
	CHECK_FALSE(render.Items[1].HasOverride);

	REQUIRE(render.Lights.size() == 2);
	CHECK(render.Lights[0].Type == Tension::RenderLightType::Point);
	CHECK(render.Lights[0].Position.y == doctest::Approx(3.0f));
	CHECK(render.Lights[0].Range == doctest::Approx(6.0f));
	CHECK(render.Lights[1].Type == Tension::RenderLightType::Spot);
	// An inner angle wider than the outer one is clamped to it.
	CHECK(render.Lights[1].InnerAngle <= render.Lights[1].OuterAngle);

	CHECK_FALSE(render.HasSun);
	CHECK_FALSE(render.Sun.CastShadows);
	CHECK(render.Post.Exposure == doctest::Approx(1.5f));
	CHECK(render.Post.Tonemap == Tension::Tonemapper::None);
	CHECK_FALSE(render.Environment.ShowSky);
	CHECK(render.Environment.BackgroundColor.x == doctest::Approx(0.5f));
	CHECK(render.Camera.Position.z > 0.0f);
}

TEST_CASE("A render scene reports missing assets and keeps the rest")
{
	Tension::Scene scene;
	const Tension::Entity missing = scene.CreateEntity("Missing");
	scene.AddComponent(missing, Tension::MeshComponent{"nowhere.gltf"});
	const Tension::Entity box = scene.CreateEntity("Box");
	scene.AddComponent(box, Tension::PrimitiveComponent{});
	Tension::MaterialComponent material;
	material.BaseColorTexture = "nowhere.png";
	scene.AddComponent(box, material);
	Tension::SceneSettings settings;
	settings.Environment = "nowhere.hdr";
	scene.SetSettings(settings);

	Tension::MeshLibrary meshes;
	Tension::TextureLibrary textures;
	Tension::EnvironmentLibrary environments;
	Tension::SceneAssets assets{&meshes, &textures, &environments, {}};
	std::string error;
	const Tension::RenderScene render =
		Tension::BuildRenderScene(scene, assets, Tension::DefaultSceneCamera(1.0f), {}, error);
	CHECK(error.find("nowhere.gltf") != std::string::npos);
	CHECK(error.find("nowhere.png") != std::string::npos);
	CHECK(error.find("nowhere.hdr") != std::string::npos);
	REQUIRE(render.Items.size() == 1);
	CHECK(render.Items[0].Override.BaseColorTexture == nullptr);
	CHECK(render.Environment.Hdri == nullptr);
}
