#include <doctest/doctest.h>

#include "EditorSession.h"

#include "Tension/Math/Math.h"
#include "Tension/Scene/Scene.h"
#include "Tension/Scene/SceneDocument.h"

#include <filesystem>

TEST_CASE("Parent links move children and reject a cycle")
{
	Tension::Scene scene;
	const Tension::Entity root = scene.CreateEntity("Root");
	const Tension::Entity child = scene.CreateEntity("Child");
	const Tension::Entity nested = scene.CreateEntity("Nested");
	scene.SetTranslation(root, {0.0f, 0.0f, 0.0f});
	scene.SetTranslation(child, {1.0f, 0.0f, 0.0f});
	scene.SetTranslation(nested, {1.0f, 2.0f, 0.0f});

	CHECK(scene.SetParent(child, root));
	CHECK(scene.SetParent(nested, child));
	CHECK(scene.GetParent(child) == root);
	CHECK(scene.GetChildren(root).size() == 1);
	CHECK_FALSE(scene.SetParent(root, nested));
	CHECK_FALSE(scene.GetParent(root).IsValid());

	scene.MoveWithChildren(root, {3.0f, 0.0f, 0.0f});
	CHECK(scene.GetTranslation(root).x == doctest::Approx(3.0f));
	CHECK(scene.GetTranslation(child).x == doctest::Approx(4.0f));
	CHECK(scene.GetTranslation(nested).y == doctest::Approx(2.0f));

	scene.SetTranslation(root, {0.0f, 0.0f, 0.0f});
	CHECK(scene.GetTranslation(child).x == doctest::Approx(4.0f));

	scene.DestroyEntity(root);
	CHECK_FALSE(scene.IsAlive(root));
	CHECK_FALSE(scene.IsAlive(child));
	CHECK_FALSE(scene.IsAlive(nested));
}

TEST_CASE("Editor parent, frame, undo, and save keep the hierarchy")
{
	Tension::Editor::EditorSession session;
	const Tension::Entity root = session.CreateShape(Tension::PrimitiveShape::Cube);
	const Tension::Entity child = session.CreateEntity("Child");
	REQUIRE(root);
	REQUIRE(child);
	CHECK(session.SetTranslation({2.0f, 0.0f, 0.0f}));
	CHECK(session.Select(root));
	CHECK(session.SetParent(child, root));
	CHECK(session.GetScene().GetParent(child) == root);

	CHECK(session.Select(root));
	CHECK(session.SetTranslation({5.0f, 0.0f, 0.0f}));
	CHECK(session.GetScene().GetTranslation(child).x == doctest::Approx(7.0f));

	const Tension::Bounds bounds = session.SelectionBounds();
	CHECK(bounds.Valid);
	CHECK(session.FrameSelection());
	CHECK(glm::length(session.GetViewport().GetCamera().Position() - Tension::Vector3(5.0f, 0.0f, 0.0f)) > 0.5f);

	CHECK(session.Undo());
	const Tension::Entity restoredRoot = session.GetScene().FindEntity("Cube");
	const Tension::Entity restoredChild = session.GetScene().FindEntity("Child");
	REQUIRE(restoredRoot);
	REQUIRE(restoredChild);
	CHECK(session.GetScene().GetTranslation(restoredRoot).x == doctest::Approx(0.0f));
	CHECK(session.GetScene().GetParent(restoredChild) == restoredRoot);
	CHECK(session.Undo());
	CHECK_FALSE(session.GetScene().GetParent(session.GetScene().FindEntity("Child")).IsValid());

	CHECK(session.SetParent(session.GetScene().FindEntity("Child"), session.GetScene().FindEntity("Cube")));
	const std::filesystem::path path = std::filesystem::temp_directory_path() / "tension-hierarchy" / "tree.tscene";
	std::filesystem::create_directories(path.parent_path());
	CHECK(session.Save(path));

	Tension::Editor::EditorSession loaded;
	CHECK(loaded.Load(path));
	const Tension::Entity loadedRoot = loaded.GetScene().FindEntity("Cube");
	const Tension::Entity loadedChild = loaded.GetScene().FindEntity("Child");
	REQUIRE(loadedRoot);
	REQUIRE(loadedChild);
	CHECK(loaded.GetScene().GetParent(loadedChild) == loadedRoot);
	CHECK(loaded.EnterPlay());
	CHECK(loaded.StopPlay());
	CHECK(loaded.GetScene().GetParent(loaded.GetScene().FindEntity("Child")) == loaded.GetScene().FindEntity("Cube"));
}
