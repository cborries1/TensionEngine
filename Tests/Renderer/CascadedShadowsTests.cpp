#include <doctest/doctest.h>

#include "Tension/Renderer/CascadedShadows.h"

#include <cmath>

namespace
{

	Tension::Mat4 ViewAt(Tension::Vector3 eye, Tension::Vector3 target)
	{
		return glm::lookAt(eye, target, Tension::Vector3(0.0f, 1.0f, 0.0f));
	}

	bool Inside(const Tension::Mat4& viewProjection, Tension::Vector3 point)
	{
		const Tension::Vector4 clip = viewProjection * Tension::Vector4(point, 1.0f);
		const Tension::Vector3 ndc = Tension::Vector3(clip) / clip.w;
		return std::abs(ndc.x) <= 1.0001f && std::abs(ndc.y) <= 1.0001f && ndc.z >= -0.0001f && ndc.z <= 1.0001f;
	}

} // namespace

TEST_CASE("Cascades split the shadow range and grow with distance")
{
	Tension::ShadowSettings settings;
	settings.MaxDistance = 100.0f;
	const Tension::Mat4 view = ViewAt({0.0f, 2.0f, 10.0f}, {0.0f, 0.0f, 0.0f});
	const Tension::ShadowCascades cascades = Tension::ComputeShadowCascades(
		view, glm::radians(60.0f), 16.0f / 9.0f, 0.1f, 1000.0f, {-0.4f, -1.0f, -0.3f}, settings);

	float previous = 0.1f;
	for (const Tension::ShadowCascade& cascade : cascades)
	{
		CHECK(cascade.SplitFar > previous);
		CHECK(cascade.TexelWorldSize > 0.0f);
		previous = cascade.SplitFar;
	}
	CHECK(cascades.back().SplitFar == doctest::Approx(100.0f));
	for (std::size_t index = 1; index < cascades.size(); ++index)
		CHECK(cascades[index].TexelWorldSize > cascades[index - 1].TexelWorldSize);

	// The far shadow edge never exceeds the camera far plane.
	const Tension::ShadowCascades short_ =
		Tension::ComputeShadowCascades(view, glm::radians(60.0f), 1.0f, 0.1f, 20.0f, {0.0f, -1.0f, 0.0f}, settings);
	CHECK(short_.back().SplitFar == doctest::Approx(20.0f));
}

TEST_CASE("Each cascade contains its slice of the view frustum")
{
	Tension::ShadowSettings settings;
	settings.MaxDistance = 60.0f;
	const float fov = glm::radians(70.0f);
	const float aspect = 1.6f;
	const Tension::Vector3 eye(3.0f, 5.0f, 8.0f);
	const Tension::Mat4 view = ViewAt(eye, {0.0f, 0.0f, 0.0f});
	const Tension::Mat4 inverseView = glm::inverse(view);
	const Tension::ShadowCascades cascades =
		Tension::ComputeShadowCascades(view, fov, aspect, 0.1f, 500.0f, {0.3f, -1.0f, 0.2f}, settings);

	float sliceNear = 0.1f;
	for (const Tension::ShadowCascade& cascade : cascades)
	{
		for (const float depth : {sliceNear, cascade.SplitFar})
		{
			const float halfY = std::tan(fov * 0.5f) * depth;
			const float halfX = halfY * aspect;
			for (const float sx : {-1.0f, 1.0f})
			{
				for (const float sy : {-1.0f, 1.0f})
				{
					const Tension::Vector3 corner =
						Tension::Vector3(inverseView * Tension::Vector4(sx * halfX, sy * halfY, -depth, 1.0f));
					CHECK(Inside(cascade.ViewProjection, corner));
				}
			}
		}
		sliceNear = cascade.SplitFar;
	}
}

TEST_CASE("Cascade projections are snapped to whole shadow texels")
{
	Tension::ShadowSettings settings;
	settings.Resolution = 1024;
	const Tension::Vector3 light(-0.5f, -1.0f, -0.2f);
	const Tension::Mat4 view = ViewAt({0.0f, 2.0f, 10.0f}, {0.0f, 0.0f, 0.0f});
	const Tension::ShadowCascades cascades =
		Tension::ComputeShadowCascades(view, glm::radians(60.0f), 1.5f, 0.1f, 500.0f, light, settings);

	// The world origin lands on a texel corner, so a moving camera does not make shadows crawl.
	for (const Tension::ShadowCascade& cascade : cascades)
	{
		const Tension::Vector4 origin = cascade.ViewProjection * Tension::Vector4(0.0f, 0.0f, 0.0f, 1.0f);
		const float texelsX = origin.x * static_cast<float>(settings.Resolution) * 0.5f;
		const float texelsY = origin.y * static_cast<float>(settings.Resolution) * 0.5f;
		CHECK(std::abs(texelsX - std::round(texelsX)) < 1.0e-2f);
		CHECK(std::abs(texelsY - std::round(texelsY)) < 1.0e-2f);
	}

	// A straight-down light uses a different up vector and still produces a valid projection.
	const Tension::ShadowCascades overhead =
		Tension::ComputeShadowCascades(view, glm::radians(60.0f), 1.5f, 0.1f, 500.0f, {0.0f, -1.0f, 0.0f}, settings);
	CHECK(std::isfinite(overhead[0].ViewProjection[0][0]));
	const Tension::ShadowCascades zero =
		Tension::ComputeShadowCascades(view, glm::radians(60.0f), 1.5f, 0.1f, 500.0f, {0.0f, 0.0f, 0.0f}, settings);
	CHECK(std::isfinite(zero[0].ViewProjection[0][0]));
}
