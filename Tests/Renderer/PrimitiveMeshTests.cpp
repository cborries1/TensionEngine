#include <doctest/doctest.h>

#include "EditorSession.h"

#include "Tension/Renderer/PrimitiveMesh.h"
#include "Tension/Scene/SceneDocument.h"

#include <filesystem>

TEST_CASE("Cube sphere and plane primitives build indexed meshes")
{
	Tension::PrimitiveComponent cube;
	cube.Shape = Tension::PrimitiveShape::Cube;
	cube.Size = {2.0f, 2.0f, 2.0f};
	const Tension::Mesh cubeMesh = Tension::CreatePrimitiveMesh(cube);
	REQUIRE(cubeMesh.Primitives.size() == 1);
	CHECK(cubeMesh.Primitives[0].Indices.size() == 36);
	CHECK(cubeMesh.Primitives[0].Vertices[0].Position.x == doctest::Approx(-1.0f));

	Tension::PrimitiveComponent sphere;
	sphere.Shape = Tension::PrimitiveShape::Sphere;
	sphere.Size = {1.0f, 1.0f, 1.0f};
	const Tension::Mesh sphereMesh = Tension::CreatePrimitiveMesh(sphere);
	CHECK(sphereMesh.Primitives[0].Indices.size() > 12);

	Tension::PrimitiveComponent plane;
	plane.Shape = Tension::PrimitiveShape::Plane;
	plane.Size = {4.0f, 0.0f, 4.0f};
	const Tension::Mesh planeMesh = Tension::CreatePrimitiveMesh(plane);
	CHECK(planeMesh.Primitives[0].Indices.size() == 6);
}

TEST_CASE("Editor creates a cube that saves and renders")
{
	Tension::Editor::EditorSession session;
	const Tension::Entity cube = session.CreateShape(Tension::PrimitiveShape::Cube);
	REQUIRE(cube);
	CHECK(session.GetScene().HasComponent<Tension::BoxColliderComponent>(cube));

	std::string error;
	const Tension::RenderWorld world = session.BuildRenderWorld(error);
	CHECK(error.empty());
	REQUIRE(world.Instances.size() == 1);
	REQUIRE(world.Instances[0].Geometry != nullptr);
	CHECK(world.Instances[0].Geometry->Primitives[0].Indices.size() == 36);

	const std::filesystem::path path = std::filesystem::temp_directory_path() / "tension-primitive" / "shapes.tscene";
	std::filesystem::create_directories(path.parent_path());
	CHECK(session.Save(path));

	Tension::Editor::EditorSession loaded;
	CHECK(loaded.Load(path));
	const Tension::Entity found = loaded.GetScene().FindEntity("Cube");
	REQUIRE(found);
	const Tension::PrimitiveComponent* primitive =
		loaded.GetScene().TryGetComponent<Tension::PrimitiveComponent>(found);
	REQUIRE(primitive != nullptr);
	CHECK(primitive->Shape == Tension::PrimitiveShape::Cube);
	CHECK(primitive->Size.y == doctest::Approx(1.0f));

	std::string text;
	const Tension::SceneDocumentResult written = Tension::SceneDocument::Write(loaded.GetScene(), text);
	CHECK(written.Ok);
	CHECK(text.find("primitive cube") != std::string::npos);
}
