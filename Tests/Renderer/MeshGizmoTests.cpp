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

TEST_CASE("Rotate gizmo turns a mesh around the picked axis")
{
	const Tension::GizmoRay hitRay{Tension::Vector3(1.0f, 2.0f, 0.0f), Tension::Vector3(0.0f, -1.0f, 0.0f)};
	const std::optional<Tension::GizmoHit> hit =
		Tension::MeshGizmo::PickRotate(Tension::Vector3(0.0f), hitRay, 1.0f, 0.1f);
	REQUIRE(hit.has_value());
	CHECK(hit->Axis == Tension::GizmoAxis::Y);

	const Tension::GizmoRay missRay{Tension::Vector3(3.0f, 2.0f, 0.0f), Tension::Vector3(0.0f, -1.0f, 0.0f)};
	CHECK_FALSE(Tension::MeshGizmo::PickRotate(Tension::Vector3(0.0f), missRay, 1.0f, 0.1f).has_value());

	const Tension::GizmoRay start{Tension::Vector3(1.0f, 2.0f, 0.0f), Tension::Vector3(0.0f, -1.0f, 0.0f)};
	const Tension::GizmoRay current{Tension::Vector3(0.0f, 2.0f, 1.0f), Tension::Vector3(0.0f, -1.0f, 0.0f)};
	const Tension::Quaternion identity(1.0f, 0.0f, 0.0f, 0.0f);
	const Tension::Quaternion rotated =
		Tension::MeshGizmo::Rotate(identity, Tension::GizmoAxis::Y, Tension::Vector3(0.0f), start, current);
	const Tension::Vector3 turned = rotated * Tension::Vector3(1.0f, 0.0f, 0.0f);
	CHECK(turned.x == doctest::Approx(0.0f).epsilon(1.0e-4));
	CHECK(turned.y == doctest::Approx(0.0f).epsilon(1.0e-4));
	CHECK(turned.z == doctest::Approx(1.0f).epsilon(1.0e-4));
}

TEST_CASE("Scale gizmo changes the local scale along the picked axis")
{
	const Tension::GizmoRay hitRay{Tension::Vector3(0.4f, 1.0f, 0.0f), Tension::Vector3(0.0f, -1.0f, 0.0f)};
	const std::optional<Tension::GizmoHit> hit =
		Tension::MeshGizmo::PickScale(Tension::Vector3(0.0f), hitRay, 1.0f, 0.1f);
	REQUIRE(hit.has_value());
	CHECK(hit->Axis == Tension::GizmoAxis::X);

	const Tension::GizmoRay start{Tension::Vector3(0.0f, 2.0f, 0.0f), Tension::Vector3(0.0f, -1.0f, 0.0f)};
	const Tension::GizmoRay current{Tension::Vector3(3.0f, 2.0f, 0.0f), Tension::Vector3(0.0f, -1.0f, 0.0f)};
	const Tension::Quaternion identity(1.0f, 0.0f, 0.0f, 0.0f);
	const Tension::Vector3 scaled = Tension::MeshGizmo::Scale(Tension::Vector3(1.0f), identity, Tension::GizmoAxis::X,
															  Tension::Vector3(0.0f), start, current);
	CHECK(scaled.x == doctest::Approx(4.0f).epsilon(1.0e-4));
	CHECK(scaled.y == doctest::Approx(1.0f).epsilon(1.0e-4));
	CHECK(scaled.z == doctest::Approx(1.0f).epsilon(1.0e-4));
}
