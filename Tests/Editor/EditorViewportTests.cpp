#include <doctest/doctest.h>

#include "EditorViewport.h"

#include "Tension/Renderer/MeshLibrary.h"
#include "Tension/Scene/Scene.h"

TEST_CASE("Viewport camera orbits, pans, zooms, and flies")
{
	Tension::Editor::EditorViewport viewport;
	viewport.SetSize(800, 600);
	viewport.LookFrom(Tension::Vector3(0.0f, 0.0f, 10.0f), Tension::Vector3(0.0f));
	CHECK(viewport.GetCamera().Position().z == doctest::Approx(10.0f).epsilon(1.0e-4));
	CHECK(viewport.GetDistance() == doctest::Approx(10.0f));

	// Orbiting keeps the distance to the pivot.
	viewport.Orbit(200.0f, 0.0f);
	CHECK(glm::length(viewport.GetCamera().Position() - viewport.GetPivot()) == doctest::Approx(10.0f).epsilon(1.0e-4));
	CHECK(viewport.GetCamera().Position().x != doctest::Approx(0.0f));

	// Zooming in moves toward the pivot.
	viewport.Zoom(2.0f);
	CHECK(viewport.GetDistance() < 10.0f);

	// Panning moves the pivot and the camera together.
	viewport.LookFrom(Tension::Vector3(0.0f, 0.0f, 10.0f), Tension::Vector3(0.0f));
	viewport.Pan(-100.0f, 0.0f);
	CHECK(viewport.GetPivot().x > 0.0f);
	CHECK(viewport.GetCamera().Position().x == doctest::Approx(viewport.GetPivot().x));

	// Looking turns in place.
	viewport.LookFrom(Tension::Vector3(0.0f, 0.0f, 10.0f), Tension::Vector3(0.0f));
	viewport.Look(150.0f, 0.0f);
	CHECK(viewport.GetCamera().Position().z == doctest::Approx(10.0f).epsilon(1.0e-3));

	// Flying forward moves along the view direction.
	viewport.LookFrom(Tension::Vector3(0.0f, 0.0f, 10.0f), Tension::Vector3(0.0f));
	viewport.SetFlySpeed(2.0f);
	viewport.Fly(Tension::Vector3(0.0f, 0.0f, 1.0f), 1.0f, false);
	CHECK(viewport.GetCamera().Position().z == doctest::Approx(8.0f).epsilon(1.0e-3));
	viewport.Fly(Tension::Vector3(0.0f, 0.0f, 1.0f), 1.0f, true);
	CHECK(viewport.GetCamera().Position().z == doctest::Approx(2.0f).epsilon(1.0e-3));
}

TEST_CASE("Viewport picks the nearest mesh, a light marker, and frames the selection")
{
	Tension::Scene scene;
	Tension::MeshLibrary meshes;
	const Tension::Entity near = scene.CreateEntity("Near");
	scene.AddComponent(near, Tension::PrimitiveComponent{});
	scene.SetTranslation(near, {0.0f, 0.0f, 2.0f});
	const Tension::Entity far = scene.CreateEntity("Far");
	scene.AddComponent(far, Tension::PrimitiveComponent{});
	const Tension::Entity lamp = scene.CreateEntity("Lamp");
	scene.AddComponent(lamp, Tension::PointLightComponent{});
	scene.SetTranslation(lamp, {5.0f, 0.0f, 0.0f});
	const Tension::Entity prefab = scene.CreatePrefab("Hidden");
	scene.AddComponent(prefab, Tension::PrimitiveComponent{});

	Tension::Editor::EditorViewport viewport;
	const Tension::Editor::ViewportRay ray{Tension::Vector3(0.0f, 0.0f, 10.0f), Tension::Vector3(0.0f, 0.0f, -1.0f)};
	std::optional<Tension::Entity> picked = viewport.Pick(scene, meshes, ray);
	REQUIRE(picked.has_value());
	CHECK(*picked == near);

	const Tension::Editor::ViewportRay lampRay{Tension::Vector3(5.0f, 0.0f, 10.0f),
											   Tension::Vector3(0.0f, 0.0f, -1.0f)};
	picked = viewport.Pick(scene, meshes, lampRay);
	REQUIRE(picked.has_value());
	CHECK(*picked == lamp);

	const Tension::Editor::ViewportRay miss{Tension::Vector3(0.0f, 50.0f, 10.0f), Tension::Vector3(0.0f, 0.0f, -1.0f)};
	CHECK_FALSE(viewport.Pick(scene, meshes, miss).has_value());

	// A non-uniformly scaled box is picked by its scaled surface.
	scene.SetScale(far, {10.0f, 1.0f, 1.0f});
	const Tension::Editor::ViewportRay side{Tension::Vector3(4.0f, 0.0f, 10.0f), Tension::Vector3(0.0f, 0.0f, -1.0f)};
	picked = viewport.Pick(scene, meshes, side);
	REQUIRE(picked.has_value());
	CHECK(*picked == far);

	viewport.Select(near);
	const Tension::Bounds bounds = viewport.WorldBounds(scene, meshes, near);
	REQUIRE(bounds.Valid);
	CHECK(bounds.Center().z == doctest::Approx(2.0f));
	viewport.FrameSelection(scene, meshes);
	CHECK(viewport.GetPivot().z == doctest::Approx(2.0f));
	CHECK(viewport.GetDistance() > 0.5f);
	CHECK(viewport.GetDistance() < 10.0f);
}

TEST_CASE("Viewport gizmo settings")
{
	Tension::Editor::EditorViewport viewport;
	CHECK(viewport.GetTool() == Tension::Editor::GizmoTool::Translate);
	CHECK(viewport.GetSpace() == Tension::Editor::GizmoSpace::World);
	viewport.SetTool(Tension::Editor::GizmoTool::Scale);
	viewport.SetSpace(Tension::Editor::GizmoSpace::Local);
	viewport.GetSnap().Enabled = true;
	CHECK(viewport.GetTool() == Tension::Editor::GizmoTool::Scale);
	CHECK(viewport.GetSpace() == Tension::Editor::GizmoSpace::Local);
	CHECK(viewport.GetSnap().Enabled);
	CHECK(viewport.GetSnap().RotateDegrees > 0.0f);
}
