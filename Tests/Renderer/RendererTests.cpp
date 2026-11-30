#include <doctest/doctest.h>

#include "Tension/Platform/GraphicsDevice.h"
#include "Tension/Renderer/Mesh.h"
#include "Tension/Renderer/Renderer.h"

namespace
{

	Tension::Mesh TriangleMesh()
	{
		Tension::Mesh mesh;
		Tension::MeshPrimitive primitive;
		primitive.Vertices.push_back({Tension::Vector3(0.0f, 0.0f, 0.0f), Tension::Vector3(0.0f, 1.0f, 0.0f),
									  Tension::Vector4(1.0f, 0.0f, 0.0f, 1.0f), Tension::Vector2(0.0f)});
		primitive.Vertices.push_back({Tension::Vector3(1.0f, 0.0f, 0.0f), Tension::Vector3(0.0f, 1.0f, 0.0f),
									  Tension::Vector4(1.0f, 0.0f, 0.0f, 1.0f), Tension::Vector2(1.0f, 0.0f)});
		primitive.Vertices.push_back({Tension::Vector3(0.0f, 0.0f, 1.0f), Tension::Vector3(0.0f, 1.0f, 0.0f),
									  Tension::Vector4(1.0f, 0.0f, 0.0f, 1.0f), Tension::Vector2(0.0f, 1.0f)});
		primitive.Indices = {0, 1, 2};
		mesh.Primitives.push_back(std::move(primitive));
		mesh.Materials.push_back(Tension::PbrMaterial{});
		return mesh;
	}

	Tension::RenderWorld ValidWorld(const Tension::Mesh& mesh)
	{
		Tension::RenderWorld world;
		world.Instances.push_back({&mesh, Tension::Mat4(1.0f)});
		world.SceneCamera.SetPerspective(Tension::Pi * 0.5f, 1.0f, 0.1f, 50.0f);
		world.SceneCamera.LookAt(Tension::Vector3(0.0f, 2.0f, 4.0f), Tension::Vector3(0.0f),
								 Tension::Vector3(0.0f, 1.0f, 0.0f));
		world.Sun.Direction = Tension::Vector3(-0.2f, -1.0f, -0.3f);
		world.Width = 64;
		world.Height = 48;
		return world;
	}

} // namespace

TEST_CASE("Renderer prepares a PBR frame without a Vulkan device")
{
	const std::unique_ptr<Tension::GraphicsDevice> device =
		Tension::GraphicsDevice::Create(Tension::GraphicsApi::Vulkan);
	REQUIRE(device != nullptr);
	CHECK_FALSE(device->IsAcquired());

	const Tension::Mesh mesh = TriangleMesh();
	Tension::Renderer renderer(*device);
	const Tension::RenderSubmission submission = renderer.Draw(ValidWorld(mesh));

	CHECK(submission.Gpu == Tension::GpuSubmitStatus::NotAcquired);
	CHECK(submission.Error.empty());
	REQUIRE(submission.Frame.has_value());
	CHECK(submission.Frame->PrimitiveCount == 1);
	CHECK(submission.Frame->ShadowsEnabled);
	CHECK(submission.Frame->Width == 64);
	CHECK(submission.Frame->Height == 48);
	CHECK(submission.Frame->UsingNeutralEnvironment);
	CHECK(submission.Frame->Environment != nullptr);
	CHECK(submission.Frame->SsaoSamples.size() ==
		  static_cast<std::size_t>(submission.Frame->AmbientOcclusion.SampleCount));

	float weight = 0.0f;
	for (float tap : submission.Frame->ShadowPcfWeights)
		weight += tap;
	CHECK(weight == doctest::Approx(1.0f).epsilon(1.0e-4));

	const Tension::Vector3 neutral = renderer.Environment().SampleIrradiance(Tension::Vector3(0.0f, 1.0f, 0.0f));
	CHECK(neutral.x == doctest::Approx(0.5f).epsilon(0.05));
	CHECK(neutral.y == doctest::Approx(0.5f).epsilon(0.05));
	CHECK(neutral.z == doctest::Approx(0.5f).epsilon(0.05));
}

TEST_CASE("Renderer rejects an invalid camera and a missing mesh")
{
	const std::unique_ptr<Tension::GraphicsDevice> device =
		Tension::GraphicsDevice::Create(Tension::GraphicsApi::Vulkan);
	Tension::Renderer renderer(*device);
	Tension::RenderWorld world;
	world.SceneCamera.SetPerspective(0.0f, 1.0f, 0.1f, 10.0f);
	const Tension::RenderSubmission invalidCamera = renderer.Draw(world);
	CHECK_FALSE(invalidCamera.Error.empty());
	CHECK_FALSE(invalidCamera.Frame.has_value());
	CHECK(invalidCamera.Gpu != Tension::GpuSubmitStatus::Submitted);

	const Tension::Mesh mesh = TriangleMesh();
	Tension::RenderWorld missing = ValidWorld(mesh);
	missing.Instances[0].Geometry = nullptr;
	const Tension::RenderSubmission missingMesh = renderer.Draw(missing);
	CHECK_FALSE(missingMesh.Error.empty());
	CHECK_FALSE(missingMesh.Frame.has_value());
}

TEST_CASE("PBR shaders compile to SPIR-V")
{
	const std::unique_ptr<Tension::GraphicsDevice> device =
		Tension::GraphicsDevice::Create(Tension::GraphicsApi::Vulkan);
	std::string error;
	const bool compiled = device->CompilePbrShaders(error);
	CHECK(compiled);
	CHECK(error.empty());
}
