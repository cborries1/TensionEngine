#include <doctest/doctest.h>

#include "Tension/Renderer/ShadowMap.h"

#include <cmath>
#include <vector>

TEST_CASE("Directional shadow projection contains the scene bounds")
{
	Tension::Bounds bounds;
	bounds.Expand(Tension::Vector3(-1.0f, -2.0f, -0.5f));
	bounds.Expand(Tension::Vector3(2.0f, 1.0f, 3.0f));
	Tension::DirectionalLight light;
	light.Direction = Tension::Vector3(0.2f, -1.0f, 0.1f);
	Tension::ShadowSettings settings;
	settings.Resolution = 32;
	settings.NormalBias = 0.0f;
	settings.NormalBias = 0.0f;
	const Tension::ShadowMap shadow = Tension::ShadowMap::Create(bounds, light, settings);

	for (int index = 0; index < 8; ++index)
	{
		const Tension::Vector3 corner((index & 1) != 0 ? bounds.Max.x : bounds.Min.x,
									  (index & 2) != 0 ? bounds.Max.y : bounds.Min.y,
									  (index & 4) != 0 ? bounds.Max.z : bounds.Min.z);
		const Tension::ShadowProjection projection = shadow.Project(corner, Tension::Vector3(0.0f, 1.0f, 0.0f));
		CHECK(projection.Inside);
	}
}

TEST_CASE("PCF weights are normalized and the disk stays inside the unit circle")
{
	Tension::Bounds bounds;
	bounds.Expand(Tension::Vector3(-1.0f));
	bounds.Expand(Tension::Vector3(1.0f));
	Tension::ShadowSettings settings;
	settings.TapCount = 16;
	const Tension::ShadowMap shadow = Tension::ShadowMap::Create(bounds, {}, settings);

	float weight = 0.0f;
	for (std::size_t i = 0; i < shadow.PcfWeights().size(); ++i)
	{
		weight += shadow.PcfWeights()[i];
		CHECK(glm::length(shadow.PcfOffsets()[i]) <= 1.0f + 1.0e-4f);
	}
	CHECK(weight == doctest::Approx(1.0f).epsilon(1.0e-4));
	CHECK(shadow.PenumbraTexels(0.8f, 0.4f) > shadow.PenumbraTexels(0.5f, 0.4f));
}

TEST_CASE("Soft shadow sampling darkens a receiver behind a blocker")
{
	Tension::Bounds bounds;
	bounds.Expand(Tension::Vector3(-1.0f));
	bounds.Expand(Tension::Vector3(1.0f));
	Tension::DirectionalLight light;
	light.Direction = Tension::Vector3(0.0f, -1.0f, 0.0f);
	Tension::ShadowSettings settings;
	settings.Resolution = 16;
	settings.DepthBias = 0.0f;
	settings.NormalBias = 0.0f;
	settings.LightSize = 0.0f;
	settings.TapCount = 4;
	const Tension::ShadowMap shadow = Tension::ShadowMap::Create(bounds, light, settings);
	const Tension::Vector3 center = bounds.Center();
	const Tension::ShadowProjection projection = shadow.Project(center, Tension::Vector3(0.0f, 1.0f, 0.0f));
	REQUIRE(projection.Inside);

	std::vector<float> far(static_cast<std::size_t>(settings.Resolution * settings.Resolution), 1.0f);
	std::vector<float> blocked(far.size(), 0.0f);
	const float lit = shadow.SampleVisibility(far.data(), center, Tension::Vector3(0.0f, 1.0f, 0.0f));
	const float shadowing = shadow.SampleVisibility(blocked.data(), center, Tension::Vector3(0.0f, 1.0f, 0.0f));
	CHECK(lit == doctest::Approx(1.0f).epsilon(1.0e-4));
	CHECK(shadowing == doctest::Approx(0.0f).epsilon(1.0e-4));
	CHECK(projection.Depth > 0.0f);
}
