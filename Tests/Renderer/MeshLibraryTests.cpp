#include <doctest/doctest.h>

#include "Tension/Renderer/MeshLibrary.h"

#include <cstdint>
#include <filesystem>
#include <fstream>

namespace
{

	std::filesystem::path WriteTriangle(const std::filesystem::path& directory)
	{
		std::filesystem::create_directories(directory);
		const float positions[] = {0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f};
		const std::uint16_t indices[] = {0, 1, 2};
		{
			std::ofstream bin(directory / "triangle.bin", std::ios::binary);
			bin.write(reinterpret_cast<const char*>(positions), sizeof(positions));
			bin.write(reinterpret_cast<const char*>(indices), sizeof(indices));
		}

		std::ofstream gltf(directory / "triangle.gltf");
		gltf << R"({
			"asset":{"version":"2.0"},
			"scenes":[{"nodes":[0]}],
			"nodes":[{"mesh":0}],
			"meshes":[{"name":"Triangle","primitives":[{"attributes":{"POSITION":0},"indices":1,"material":0}]}],
			"materials":[{"name":"Paint","pbrMetallicRoughness":{"baseColorFactor":[0.2,0.3,0.4,1],"metallicFactor":0.1,"roughnessFactor":0.9}}],
			"accessors":[
				{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"},
				{"bufferView":1,"componentType":5123,"count":3,"type":"SCALAR"}
			],
			"bufferViews":[
				{"buffer":0,"byteOffset":0,"byteLength":36},
				{"buffer":0,"byteOffset":36,"byteLength":6}
			],
			"buffers":[{"uri":"triangle.bin","byteLength":42}]
		})";
		return directory / "triangle.gltf";
	}

} // namespace

TEST_CASE("Mesh library imports a glTF and replaces material factors")
{
	const std::filesystem::path directory = std::filesystem::temp_directory_path() / "tension-mesh-library";
	const std::filesystem::path path = WriteTriangle(directory);

	Tension::MeshLibrary library;
	std::string error;
	const Tension::Mesh* mesh = library.Load(path, error);
	REQUIRE(mesh != nullptr);
	CHECK(error.empty());
	REQUIRE(mesh->Primitives.size() == 1);
	REQUIRE(mesh->Materials.size() == 1);
	CHECK(mesh->Materials[0].Name == "Paint");
	CHECK(mesh->Materials[0].BaseColorFactor.x == doctest::Approx(0.2f));
	CHECK(mesh->Primitives[0].Vertices.size() == 3);

	const Tension::Mesh* again = library.Load(path, error);
	CHECK(again == mesh);

	CHECK(mesh->Revision != 0);
	CHECK(mesh->Materials[0].Name == "Paint");

	// A shape is generated once per size and keeps its revision.
	Tension::PrimitiveComponent cube;
	const Tension::Mesh* shape = library.Shape(cube);
	REQUIRE(shape != nullptr);
	CHECK(library.Shape(cube) == shape);
	CHECK(shape->Revision != 0);
	CHECK(shape->Revision != mesh->Revision);
	cube.Size = {2.0f, 1.0f, 1.0f};
	CHECK(library.Shape(cube) != shape);

	const Tension::Mesh* missing = library.Load(directory / "missing.gltf", error);
	CHECK(missing == nullptr);
	CHECK_FALSE(error.empty());
}
