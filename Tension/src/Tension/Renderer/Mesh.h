#pragma once

#include "Tension/Renderer/Bounds.h"
#include "Tension/Renderer/PbrMaterial.h"
#include "Tension/Renderer/Texture.h"

#include <cstdint>
#include <string>
#include <vector>

namespace Tension
{

	// Interleaved mesh vertex. The offsets are the GPU vertex layout.
	struct MeshVertex
	{
		Vector3 Position{0.0f};
		Vector3 Normal{0.0f, 1.0f, 0.0f};
		Vector4 Tangent{1.0f, 0.0f, 0.0f, 1.0f};
		Vector2 TexCoord{0.0f};
	};

	struct MeshPrimitive
	{
		std::vector<MeshVertex> Vertices;
		std::vector<std::uint32_t> Indices;
		std::uint32_t MaterialIndex = 0;
		Mat4 LocalToWorld{1.0f};
	};

	struct Mesh
	{
		std::string Name;
		std::vector<MeshPrimitive> Primitives;
		std::vector<PbrMaterial> Materials;
		std::vector<Texture> Textures;
		// Unique per imported or generated asset. A reimport gets a new revision so GPU copies refresh.
		std::uint64_t Revision = 0;

		// Exact bounds of every vertex under instanceTransform.
		Bounds ComputeBounds(const Mat4& instanceTransform) const;
	};

	// A process-wide counter for Mesh::Revision and other asset revisions. Never returns 0.
	std::uint64_t NextAssetRevision();

	// Replaces each tangent with a basis derived from positions, normals, and texture coordinates.
	void GenerateTangents(MeshPrimitive& primitive);

} // namespace Tension
