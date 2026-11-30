#include <doctest/doctest.h>

#include "Tension/Renderer/MeshGizmo.h"

TEST_CASE("Translate gizmo picks the axis under the ray")
{
	const Tension::GizmoRay hitRay{Tension::Vector3(0.4f, 1.0f, 0.0f), Tension::Vector3(0.0f, -1.0f, 0.0f)};
	const std::optional<Tension::GizmoHit> hit =
		Tension::MeshGizmo::PickTranslate(Tension::Vector3(0.0f), hitRay, 1.0f, 0.1f);

	REQUIRE(hit.has_value());
	CHECK(hit->Axis == Tension::GizmoAxis::X);

	const Tension::GizmoRay missRay{Tension::Vector3(2.0f, 2.0f, 2.0f), Tension::Vector3(0.0f, -1.0f, 0.0f)};
	CHECK_FALSE(Tension::MeshGizmo::PickTranslate(Tension::Vector3(0.0f), missRay, 1.0f, 0.1f).has_value());
}

TEST_CASE("Translate gizmo ignores hits beyond the axis length")
{
	const Tension::GizmoRay ray{Tension::Vector3(5.0f, 0.0f, 0.01f), Tension::Vector3(0.0f, 0.0f, -1.0f)};
	CHECK_FALSE(Tension::MeshGizmo::PickTranslate(Tension::Vector3(0.0f), ray, 1.0f, 0.1f).has_value());
}

TEST_CASE("Translate gizmo moves a mesh along the picked axis")
{
	const Tension::GizmoRay start{Tension::Vector3(0.0f, 2.0f, 0.0f), Tension::Vector3(0.0f, -1.0f, 0.0f)};
	const Tension::GizmoRay current{Tension::Vector3(3.0f, 2.0f, 0.0f), Tension::Vector3(0.0f, -1.0f, 0.0f)};
	const Tension::Vector3 moved =
		Tension::MeshGizmo::Translate(Tension::Vector3(0.0f), Tension::GizmoAxis::X, start, current);

	CHECK(moved.x == doctest::Approx(3.0f).epsilon(1.0e-4));
	CHECK(moved.y == doctest::Approx(0.0f).epsilon(1.0e-4));
	CHECK(moved.z == doctest::Approx(0.0f).epsilon(1.0e-4));
}
