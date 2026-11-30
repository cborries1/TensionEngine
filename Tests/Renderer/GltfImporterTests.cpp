#include <doctest/doctest.h>

#include "Tension/Renderer/GltfImporter.h"

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

namespace
{

	const std::uint8_t kRedPng[] = {137, 80,  78, 71, 13, 10,  26,	10, 0,	 0,	  0,   13,	73,	 72,  68,  82, 0, 0,
									0,	 1,	  0,  0,  0,  1,   8,	6,	0,	 0,	  0,   31,	21,	 196, 137, 0,  0, 0,
									13,	 73,  68, 65, 84, 120, 218, 99, 248, 207, 192, 240, 31,	 0,	  5,   0,  1, 255,
									86,	 199, 47, 13, 0,  0,   0,	0,	73,	 69,  78,  68,	174, 66,  96,  130};

	void Append(std::vector<std::uint8_t>& bytes, const void* data, std::size_t size)
	{
		const auto* source = static_cast<const std::uint8_t*>(data);
		bytes.insert(bytes.end(), source, source + size);
	}

	std::vector<std::uint8_t> BuildTriangleGlb()
	{
		const float positions[] = {0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f};
		const float normals[] = {0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f};
		const float uvs[] = {0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f};
		const std::uint16_t indices[] = {0, 1, 2};
		std::vector<std::uint8_t> bin;
		Append(bin, positions, sizeof(positions));
		Append(bin, normals, sizeof(normals));
		Append(bin, uvs, sizeof(uvs));
		Append(bin, indices, sizeof(indices));
		bin.push_back(0);
		bin.push_back(0);
		Append(bin, kRedPng, sizeof(kRedPng));

		const std::string json = R"json({
			"asset":{"version":"2.0"},
			"scene":0,
			"scenes":[{"nodes":[0]}],
			"nodes":[{"mesh":0,"translation":[4,5,6]}],
			"meshes":[{"name":"Triangle","primitives":[{"attributes":{"POSITION":0,"NORMAL":1,"TEXCOORD_0":2},"indices":3,"material":0}]}],
			"accessors":[
				{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"},
				{"bufferView":1,"componentType":5126,"count":3,"type":"VEC3"},
				{"bufferView":2,"componentType":5126,"count":3,"type":"VEC2"},
				{"bufferView":3,"componentType":5123,"count":3,"type":"SCALAR"}
			],
			"bufferViews":[
				{"buffer":0,"byteOffset":0,"byteLength":36},
				{"buffer":0,"byteOffset":36,"byteLength":36},
				{"buffer":0,"byteOffset":72,"byteLength":24},
				{"buffer":0,"byteOffset":96,"byteLength":6},
				{"buffer":0,"byteOffset":104,"byteLength":70}
			],
			"buffers":[{"byteLength":174}],
			"materials":[{
				"name":"Paint",
				"pbrMetallicRoughness":{
					"baseColorFactor":[0.8,0.1,0.1,1],
					"metallicFactor":0.25,
					"roughnessFactor":0.75,
					"baseColorTexture":{"index":0}
				},
				"emissiveFactor":[0.1,0.2,0.3],
				"alphaMode":"MASK",
				"alphaCutoff":0.4,
				"doubleSided":true,
				"normalTexture":{"index":0,"scale":0.5},
				"occlusionTexture":{"index":0,"strength":0.8}
			}],
			"textures":[{"source":0}],
			"images":[{"bufferView":4,"mimeType":"image/png"}]
		})json";

		std::string padded = json;
		while ((padded.size() % 4) != 0)
			padded.push_back(' ');

		const std::uint32_t jsonLength = static_cast<std::uint32_t>(padded.size());
		const std::uint32_t binLength = static_cast<std::uint32_t>(bin.size());
		const std::uint32_t total = 12u + 8u + jsonLength + 8u + binLength;
		std::vector<std::uint8_t> glb;
		const std::uint32_t magic = 0x46546C67u;
		const std::uint32_t version = 2u;
		const std::uint32_t jsonType = 0x4E4F534Au;
		const std::uint32_t binType = 0x004E4942u;
		Append(glb, &magic, 4);
		Append(glb, &version, 4);
		Append(glb, &total, 4);
		Append(glb, &jsonLength, 4);
		Append(glb, &jsonType, 4);
		Append(glb, padded.data(), padded.size());
		Append(glb, &binLength, 4);
		Append(glb, &binType, 4);
		Append(glb, bin.data(), bin.size());
		return glb;
	}

} // namespace

TEST_CASE("glTF import reads a triangle, its material, and its texture")
{
	const std::vector<std::uint8_t> glb = BuildTriangleGlb();
	const Tension::GltfImport imported = Tension::GltfImporter::ImportMemory(glb.data(), glb.size(), {});

	REQUIRE(imported.Ok());
	CHECK(imported.Asset.Name == "Triangle");
	REQUIRE(imported.Asset.Primitives.size() == 1);
	REQUIRE(imported.Asset.Primitives[0].Vertices.size() == 3);
	REQUIRE(imported.Asset.Primitives[0].Indices.size() == 3);
	CHECK(imported.Asset.Primitives[0].Vertices[1].Position.x == doctest::Approx(1.0f));
	CHECK(imported.Asset.Primitives[0].Vertices[0].Normal.z == doctest::Approx(1.0f));
	CHECK(imported.Asset.Primitives[0].Vertices[1].TexCoord.x == doctest::Approx(1.0f).epsilon(1.0e-4));
	CHECK(imported.Asset.Primitives[0].Vertices[1].TexCoord.y == doctest::Approx(0.0f).epsilon(1.0e-4));
	CHECK(imported.Asset.Primitives[0].Vertices[2].TexCoord.y == doctest::Approx(1.0f));
	const Tension::Vector3 tangent(imported.Asset.Primitives[0].Vertices[0].Tangent);
	const Tension::Vector3 normal(imported.Asset.Primitives[0].Vertices[0].Normal);
	CHECK(glm::dot(tangent, normal) == doctest::Approx(0.0f).epsilon(1.0e-4));
	CHECK(tangent.x == doctest::Approx(1.0f).epsilon(1.0e-3));
	CHECK(tangent.y == doctest::Approx(0.0f).epsilon(1.0e-3));
	CHECK(tangent.z == doctest::Approx(0.0f).epsilon(1.0e-3));
	CHECK(imported.Asset.Primitives[0].Vertices[0].Tangent.w == doctest::Approx(1.0f).epsilon(1.0e-4));
	CHECK(imported.Asset.Primitives[0].LocalToWorld[3].x == doctest::Approx(4.0f));
	CHECK(imported.Asset.Primitives[0].LocalToWorld[3].y == doctest::Approx(5.0f));
	CHECK(imported.Asset.Primitives[0].LocalToWorld[3].z == doctest::Approx(6.0f));

	REQUIRE(imported.Asset.Materials.size() == 1);
	const Tension::PbrMaterial& material = imported.Asset.Materials[0];
	CHECK(material.Name == "Paint");
	CHECK(material.BaseColorFactor.x == doctest::Approx(0.8f));
	CHECK(material.MetallicFactor == doctest::Approx(0.25f));
	CHECK(material.RoughnessFactor == doctest::Approx(0.75f));
	CHECK(material.EmissiveFactor.z == doctest::Approx(0.3f));
	CHECK(material.Alpha == Tension::AlphaMode::Mask);
	CHECK(material.AlphaCutoff == doctest::Approx(0.4f));
	CHECK(material.DoubleSided);
	CHECK(material.NormalScale == doctest::Approx(0.5f));
	CHECK(material.OcclusionStrength == doctest::Approx(0.8f));
	CHECK(material.BaseColorTexture == 0);

	REQUIRE(imported.Asset.Textures.size() == 1);
	std::uint8_t red = 0;
	std::uint8_t green = 0;
	std::uint8_t blue = 0;
	std::uint8_t alpha = 0;
	imported.Asset.Textures[0].Base().LoadRgba8(0, 0, red, green, blue, alpha);
	CHECK(red == 255);
	CHECK(green == 0);
	CHECK(blue == 0);
	CHECK(alpha == 255);
}

TEST_CASE("glTF import rejects an empty buffer and a missing file")
{
	const Tension::GltfImport empty = Tension::GltfImporter::ImportMemory(nullptr, 0, {});
	CHECK_FALSE(empty.Ok());

	const char garbage[] = "not a gltf";
	const Tension::GltfImport garbageImport = Tension::GltfImporter::ImportMemory(garbage, sizeof(garbage) - 1, {});
	CHECK_FALSE(garbageImport.Ok());

	const Tension::GltfImport missing = Tension::GltfImporter::ImportFile("tension-missing-model.gltf");
	CHECK_FALSE(missing.Ok());
}

TEST_CASE("glTF import reads an external image next to the document")
{
	const std::filesystem::path directory = std::filesystem::temp_directory_path() / "tension-gltf-import";
	std::filesystem::create_directories(directory);
	const std::filesystem::path pngPath = directory / "red.png";
	const std::filesystem::path binPath = directory / "triangle.bin";
	const std::filesystem::path gltfPath = directory / "triangle.gltf";

	{
		std::ofstream png(pngPath, std::ios::binary);
		png.write(reinterpret_cast<const char*>(kRedPng), static_cast<std::streamsize>(sizeof(kRedPng)));
		const float positions[] = {0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f};
		std::ofstream bin(binPath, std::ios::binary);
		bin.write(reinterpret_cast<const char*>(positions), static_cast<std::streamsize>(sizeof(positions)));
		std::ofstream gltf(gltfPath);
		gltf << R"json({
			"asset":{"version":"2.0"},
			"meshes":[{"primitives":[{"attributes":{"POSITION":0},"material":0}]}],
			"nodes":[{"mesh":0}],
			"scenes":[{"nodes":[0]}],
			"scene":0,
			"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"}],
			"bufferViews":[{"buffer":0,"byteLength":36}],
			"buffers":[{"uri":"triangle.bin","byteLength":36}],
			"materials":[{"pbrMetallicRoughness":{"baseColorTexture":{"index":0}}}],
			"textures":[{"source":0}],
			"images":[{"uri":"red.png"}]
		})json";
	}

	const Tension::GltfImport imported = Tension::GltfImporter::ImportFile(gltfPath);
	std::filesystem::remove_all(directory);

	REQUIRE(imported.Ok());
	REQUIRE(imported.Asset.Textures.size() == 1);
	CHECK(imported.Asset.Textures[0].Base().Width() == 1);
	CHECK(imported.Asset.Materials[0].MetallicFactor == doctest::Approx(1.0f));
	CHECK(imported.Asset.Materials[0].RoughnessFactor == doctest::Approx(1.0f));
	REQUIRE(imported.Asset.Primitives.size() == 1);
	CHECK(imported.Asset.Primitives[0].Indices.size() == 3);
}
