#include <doctest/doctest.h>

#include "Tension/Renderer/Ssao.h"

#include <vector>

TEST_CASE("SSAO samples stay inside the hemisphere")
{
	Tension::SsaoSettings settings;
	settings.SampleCount = 24;
	const Tension::SsaoKernel kernel = Tension::SsaoKernel::Create(settings);

	REQUIRE(kernel.Samples().size() == 24);
	for (const Tension::Vector3& sample : kernel.Samples())
	{
		CHECK(sample.z >= 0.0f);
		CHECK(glm::length(sample) <= 1.0f + 1.0e-4f);
	}
	CHECK(glm::length(kernel.Noise().front()) == doctest::Approx(1.0f).epsilon(1.0e-4));
}

TEST_CASE("A flat surface has no occlusion and a nearer neighbor does")
{
	Tension::Camera camera;
	camera.SetPerspective(Tension::Pi * 0.5f, 1.0f, 0.1f, 100.0f);
	camera.LookAt(Tension::Vector3(0.0f, 0.0f, 5.0f), Tension::Vector3(0.0f), Tension::Vector3(0.0f, 1.0f, 0.0f));
	Tension::SsaoSettings settings;
	settings.SampleCount = 16;
	settings.Radius = 1.5f;
	settings.Bias = 0.01f;
	settings.Power = 1.0f;
	const Tension::SsaoKernel kernel = Tension::SsaoKernel::Create(settings);

	constexpr int size = 16;
	std::vector<float> flat(static_cast<std::size_t>(size * size), -5.0f);
	std::vector<Tension::Vector3> normals(flat.size(), Tension::Vector3(0.0f, 0.0f, 1.0f));
	const std::vector<float> flatOcclusion = kernel.Evaluate(flat.data(), normals.data(), size, size, camera);
	const float flatCenter = flatOcclusion[static_cast<std::size_t>(8 * size + 8)];

	std::vector<float> wall = flat;
	for (int y = 0; y < size; ++y)
	{
		for (int x = 0; x < size; ++x)
		{
			if (x != 8 || y != 8)
				wall[static_cast<std::size_t>(y * size + x)] = -4.4f;
		}
	}
	const std::vector<float> wallOcclusion = kernel.Evaluate(wall.data(), normals.data(), size, size, camera);
	const float wallCenter = wallOcclusion[static_cast<std::size_t>(8 * size + 8)];

	CHECK(flatCenter < 0.05f);
	CHECK(wallCenter > flatCenter + 0.05f);
}

TEST_CASE("Bilateral blur spreads an occlusion impulse across equal depths")
{
	Tension::SsaoSettings settings;
	settings.Radius = 1.0f;
	const Tension::SsaoKernel kernel = Tension::SsaoKernel::Create(settings);
	constexpr int size = 7;
	std::vector<float> occlusion(static_cast<std::size_t>(size * size), 0.0f);
	std::vector<float> depth(occlusion.size(), -4.0f);
	occlusion[static_cast<std::size_t>(3 * size + 3)] = 1.0f;
	const std::vector<float> blurred = kernel.Blur(occlusion.data(), depth.data(), size, size);

	CHECK(blurred[static_cast<std::size_t>(3 * size + 3)] < 1.0f);
	CHECK(blurred[static_cast<std::size_t>(3 * size + 4)] > 0.0f);
}
