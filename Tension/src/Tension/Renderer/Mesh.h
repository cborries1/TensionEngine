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

		Bounds ComputeBounds(const Mat4& instanceTransform) const;
	};

	// Replaces each tangent with a basis derived from positions, normals, and texture coordinates.
	void GenerateTangents(MeshPrimitive& primitive);

} // namespace Tension
