#include <doctest/doctest.h>

#include "Tension/Renderer/Camera.h"
#include "Tension/Renderer/GraphicsContext.h"
#include "Tension/Renderer/PrimitiveMesh.h"
#include "Tension/Renderer/SceneRenderer.h"
#include "Tension/Scene/SceneView.h"

#include <memory>
#include <string>

// These tests draw on the GPU and read the image back. A machine without a Vulkan driver reports
// the reason and runs no GPU checks; CI uses Mesa's software Vulkan driver so they run there too.

namespace
{

	struct Gpu
	{
		std::unique_ptr<Tension::GraphicsContext> Context;
		std::unique_ptr<Tension::SceneRenderer> Renderer;
	};

	// Opening a device is slow, so every test shares one.
	Gpu* SharedGpu()
	{
		static Gpu s_Gpu;
		static bool s_Tried = false;
		static std::string s_Error;
		if (!s_Tried)
		{
			s_Tried = true;
			Tension::GraphicsContextSpec spec;
			s_Gpu.Context = Tension::GraphicsContext::Create(spec, s_Error);
			if (s_Gpu.Context != nullptr)
			{
				s_Gpu.Renderer = std::make_unique<Tension::SceneRenderer>(s_Gpu.Context->GetDevice());
				if (!s_Gpu.Renderer->Initialize(s_Error))
					s_Gpu.Renderer.reset();
			}
		}
		if (s_Gpu.Renderer == nullptr)
		{
			MESSAGE("GPU checks did not run: " << s_Error);
			return nullptr;
		}
		return &s_Gpu;
	}

	struct Pixel
	{
		int R = 0;
		int G = 0;
		int B = 0;
	};

	Pixel At(const Tension::Image& image, int x, int y)
	{
		std::uint8_t r = 0;
		std::uint8_t g = 0;
		std::uint8_t b = 0;
		std::uint8_t a = 0;
		image.LoadRgba8(x, y, r, g, b, a);
		return {r, g, b};
	}

	Pixel AtWorld(const Tension::Image& image, const Tension::Camera& camera, Tension::Vector3 world)
	{
		float x = 0.0f;
		float y = 0.0f;
		REQUIRE(
			camera.WorldToScreen(world, static_cast<float>(image.Width()), static_cast<float>(image.Height()), x, y));
		return At(image, static_cast<int>(x), static_cast<int>(y));
	}

	Tension::Image Render(Gpu& gpu, const Tension::RenderScene& scene, std::uint32_t width, std::uint32_t height)
	{
		gpu.Renderer->Render(scene, width, height);
		Tension::Image image;
		std::string error;
		REQUIRE(gpu.Renderer->ReadOutput(image, error));
		INFO(gpu.Context->TakeErrors());
		REQUIRE(image.Width() == static_cast<int>(width));
		REQUIRE(image.Height() == static_cast<int>(height));
		return image;
	}

	Tension::RenderScene BaseScene(const Tension::Camera& camera)
	{
		Tension::RenderScene scene;
		scene.Camera = Tension::ToRenderView(camera);
		scene.Post.Vignette = 0.0f;
		scene.Post.AntiAliasing = false;
		scene.Post.Bloom = false;
		return scene;
	}

	Tension::Camera LookingAt(Tension::Vector3 eye, Tension::Vector3 target, float aspect)
	{
		Tension::Camera camera;
		camera.SetPerspective(glm::radians(60.0f), aspect, 0.1f, 100.0f);
		camera.LookAt(eye, target,
					  std::abs(eye.x - target.x) + std::abs(eye.z - target.z) < 1.0e-4f
						  ? Tension::Vector3(0.0f, 0.0f, -1.0f)
						  : Tension::Vector3(0.0f, 1.0f, 0.0f));
		return camera;
	}

} // namespace

TEST_CASE("The renderer draws an unlit cube in front of the sky")
{
	Gpu* gpu = SharedGpu();
	if (gpu == nullptr)
		return;

	const Tension::Mesh cube = []
	{
		Tension::Mesh mesh = Tension::CreatePrimitiveMesh(Tension::PrimitiveComponent{});
		mesh.Revision = Tension::NextAssetRevision();
		return mesh;
	}();
	const Tension::Camera camera = LookingAt({0.0f, 0.0f, 4.0f}, {0.0f, 0.0f, 0.0f}, 1.0f);
	Tension::RenderScene scene = BaseScene(camera);
	Tension::RenderItem item;
	item.Geometry = &cube;
	item.HasOverride = true;
	item.Override.BaseColor = {0.8f, 0.05f, 0.05f, 1.0f};
	item.Override.Unlit = true;
	scene.Items.push_back(item);

	const Tension::Image image = Render(*gpu, scene, 128, 128);
	const Pixel center = At(image, 64, 64);
	CHECK(center.R > 150);
	CHECK(center.G < 60);
	CHECK(center.B < 60);
	// The top of the image is sky: blue above the horizon.
	const Pixel sky = At(image, 64, 2);
	CHECK(sky.B > sky.R);
	CHECK(gpu->Renderer->GetStats().VisibleItems == 1);

	// The image is upright: a cube moved up appears in the upper half.
	scene.Items[0].Transform = glm::translate(Tension::Mat4(1.0f), Tension::Vector3(0.0f, 1.2f, 0.0f));
	const Tension::Image raised = Render(*gpu, scene, 128, 128);
	CHECK(At(raised, 64, 30).R > 150);
	CHECK(At(raised, 64, 100).R < 150);

	// A cube behind the camera is culled.
	scene.Items[0].Transform = glm::translate(Tension::Mat4(1.0f), Tension::Vector3(0.0f, 0.0f, 20.0f));
	Render(*gpu, scene, 128, 128);
	CHECK(gpu->Renderer->GetStats().CulledItems == 1);
}

TEST_CASE("The sun casts a shadow beside a cube")
{
	Gpu* gpu = SharedGpu();
	if (gpu == nullptr)
		return;

	Tension::Mesh ground = Tension::CreatePrimitiveMesh({Tension::PrimitiveShape::Plane, {20.0f, 1.0f, 20.0f}});
	ground.Revision = Tension::NextAssetRevision();
	Tension::Mesh cube = Tension::CreatePrimitiveMesh(Tension::PrimitiveComponent{});
	cube.Revision = Tension::NextAssetRevision();

	const Tension::Camera camera = LookingAt({0.0f, 12.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, 1.0f);
	Tension::RenderScene scene = BaseScene(camera);
	scene.Post.AmbientOcclusion = false;
	scene.Sun.Direction = {1.0f, -1.0f, 0.0f};
	scene.Sun.Intensity = 4.0f;
	scene.Items.push_back({&ground, Tension::Mat4(1.0f)});
	scene.Items.push_back({&cube, glm::translate(Tension::Mat4(1.0f), Tension::Vector3(0.0f, 0.5f, 0.0f))});

	const Tension::Image shadowed = Render(*gpu, scene, 256, 256);
	const Pixel inShadow = AtWorld(shadowed, camera, {1.1f, 0.0f, 0.0f});
	const Pixel inLight = AtWorld(shadowed, camera, {-2.5f, 0.0f, 0.0f});
	CHECK(inLight.R + inLight.G + inLight.B > inShadow.R + inShadow.G + inShadow.B + 60);

	scene.Sun.CastShadows = false;
	const Tension::Image unshadowed = Render(*gpu, scene, 256, 256);
	const Pixel noShadow = AtWorld(unshadowed, camera, {1.1f, 0.0f, 0.0f});
	CHECK(noShadow.R + noShadow.G + noShadow.B > inShadow.R + inShadow.G + inShadow.B + 60);
}

TEST_CASE("An HDR environment lights a surface and fills the sky")
{
	Gpu* gpu = SharedGpu();
	if (gpu == nullptr)
		return;

	Tension::EnvironmentImage environment;
	environment.Pixels = Tension::Image::AllocateRgb32(16, 8);
	for (int y = 0; y < 8; ++y)
	{
		for (int x = 0; x < 16; ++x)
			environment.Pixels.StoreRgb32(x, y, {0.05f, 0.9f, 0.1f});
	}
	environment.Revision = Tension::NextAssetRevision();

	Tension::Mesh sphere = Tension::CreatePrimitiveMesh({Tension::PrimitiveShape::Sphere, {2.0f, 2.0f, 2.0f}});
	sphere.Revision = Tension::NextAssetRevision();
	const Tension::Camera camera = LookingAt({0.0f, 0.0f, 5.0f}, {0.0f, 0.0f, 0.0f}, 1.0f);
	Tension::RenderScene scene = BaseScene(camera);
	scene.HasSun = false;
	scene.Environment.Hdri = &environment;
	Tension::RenderItem item;
	item.Geometry = &sphere;
	item.HasOverride = true;
	item.Override.BaseColor = {1.0f, 1.0f, 1.0f, 1.0f};
	item.Override.Roughness = 1.0f;
	scene.Items.push_back(item);

	const Tension::Image image = Render(*gpu, scene, 128, 128);
	const Pixel surface = At(image, 64, 64);
	CHECK(surface.G > surface.R + 40);
	CHECK(surface.G > surface.B + 40);
	const Pixel sky = At(image, 2, 2);
	CHECK(sky.G > sky.R + 40);

	// Hiding the sky shows the background color, and image-based light still reaches the sphere.
	scene.Environment.ShowSky = false;
	scene.Environment.BackgroundColor = {1.0f, 0.0f, 0.0f};
	const Tension::Image hidden = Render(*gpu, scene, 128, 128);
	CHECK(At(hidden, 2, 2).R > 150);
	CHECK(At(hidden, 64, 64).G > At(hidden, 64, 64).R);
}

TEST_CASE("Emissive surfaces bloom past their edges, and the output resizes")
{
	Gpu* gpu = SharedGpu();
	if (gpu == nullptr)
		return;

	Tension::Mesh sphere = Tension::CreatePrimitiveMesh({Tension::PrimitiveShape::Sphere, {1.0f, 1.0f, 1.0f}});
	sphere.Revision = Tension::NextAssetRevision();
	const Tension::Camera camera = LookingAt({0.0f, 0.0f, 6.0f}, {0.0f, 0.0f, 0.0f}, 1.0f);
	Tension::RenderScene scene = BaseScene(camera);
	scene.Environment.ShowSky = false;
	scene.Environment.BackgroundColor = {0.0f, 0.0f, 0.0f};
	scene.Environment.Intensity = 0.0f;
	scene.HasSun = false;
	Tension::RenderItem item;
	item.Geometry = &sphere;
	item.HasOverride = true;
	item.Override.BaseColor = {0.0f, 0.0f, 0.0f, 1.0f};
	item.Override.Emissive = {40.0f, 40.0f, 40.0f};
	scene.Items.push_back(item);

	const Tension::Image plain = Render(*gpu, scene, 160, 120);
	scene.Post.Bloom = true;
	scene.Post.BloomStrength = 0.2f;
	const Tension::Image bloomed = Render(*gpu, scene, 160, 120);
	// A pixel just outside the sphere is black without bloom and lit with it.
	const Pixel outsidePlain = At(plain, 80, 30);
	const Pixel outsideBloom = At(bloomed, 80, 30);
	CHECK(outsidePlain.R < 10);
	CHECK(outsideBloom.R > outsidePlain.R + 10);

	const Tension::Image small = Render(*gpu, scene, 37, 23);
	CHECK(small.Width() == 37);
	CHECK(gpu->Renderer->GetWidth() == 37);
	CHECK(gpu->Renderer->GetHeight() == 23);
}
