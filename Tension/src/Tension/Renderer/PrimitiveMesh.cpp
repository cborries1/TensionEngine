#include "Tension/Renderer/PrimitiveMesh.h"

#include <cmath>
#include <cstdint>

namespace Tension
{

	namespace
	{

		float Extent(float value)
		{
			return std::max(std::abs(value), 1.0e-3f);
		}

		MeshVertex MakeVertex(Vector3 position, Vector3 normal, Vector2 texCoord)
		{
			MeshVertex vertex;
			vertex.Position = position;
			vertex.Normal = normal;
			vertex.TexCoord = texCoord;
			vertex.Tangent = Vector4(1.0f, 0.0f, 0.0f, 1.0f);
			return vertex;
		}

		void AddTriangle(MeshPrimitive& primitive, std::uint32_t a, std::uint32_t b, std::uint32_t c)
		{
			primitive.Indices.push_back(a);
			primitive.Indices.push_back(b);
			primitive.Indices.push_back(c);
		}

		void AddQuad(MeshPrimitive& primitive, Vector3 a, Vector3 b, Vector3 c, Vector3 d, Vector3 normal)
		{
			const auto base = static_cast<std::uint32_t>(primitive.Vertices.size());
			// a is the bottom-left corner seen from outside. Texture rows start at the top (v = 0), as in glTF.
			primitive.Vertices.push_back(MakeVertex(a, normal, Vector2(0.0f, 1.0f)));
			primitive.Vertices.push_back(MakeVertex(b, normal, Vector2(1.0f, 1.0f)));
			primitive.Vertices.push_back(MakeVertex(c, normal, Vector2(1.0f, 0.0f)));
			primitive.Vertices.push_back(MakeVertex(d, normal, Vector2(0.0f, 0.0f)));
			AddTriangle(primitive, base, base + 1, base + 2);
			AddTriangle(primitive, base, base + 2, base + 3);
		}

		Mesh Finish(std::string name, MeshPrimitive primitive)
		{
			Mesh mesh;
			mesh.Name = std::move(name);
			PbrMaterial material;
			material.Name = mesh.Name;
			material.BaseColorFactor = Vector4(0.72f, 0.74f, 0.78f, 1.0f);
			material.MetallicFactor = 0.0f;
			material.RoughnessFactor = 0.6f;
			mesh.Materials.push_back(material);
			primitive.MaterialIndex = 0;
			GenerateTangents(primitive);
			mesh.Primitives.push_back(std::move(primitive));
			return mesh;
		}

		Mesh CreateCube(Vector3 size)
		{
			const float x = Extent(size.x) * 0.5f;
			const float y = Extent(size.y) * 0.5f;
			const float z = Extent(size.z) * 0.5f;
			MeshPrimitive primitive;
			AddQuad(primitive, {-x, -y, z}, {x, -y, z}, {x, y, z}, {-x, y, z}, {0.0f, 0.0f, 1.0f});
			AddQuad(primitive, {x, -y, -z}, {-x, -y, -z}, {-x, y, -z}, {x, y, -z}, {0.0f, 0.0f, -1.0f});
			AddQuad(primitive, {-x, y, z}, {x, y, z}, {x, y, -z}, {-x, y, -z}, {0.0f, 1.0f, 0.0f});
			AddQuad(primitive, {-x, -y, -z}, {x, -y, -z}, {x, -y, z}, {-x, -y, z}, {0.0f, -1.0f, 0.0f});
			AddQuad(primitive, {x, -y, z}, {x, -y, -z}, {x, y, -z}, {x, y, z}, {1.0f, 0.0f, 0.0f});
			AddQuad(primitive, {-x, -y, -z}, {-x, -y, z}, {-x, y, z}, {-x, y, -z}, {-1.0f, 0.0f, 0.0f});
			return Finish("Cube", std::move(primitive));
		}

		Mesh CreatePlane(Vector3 size)
		{
			const float x = Extent(size.x) * 0.5f;
			const float z = Extent(size.z) * 0.5f;
			MeshPrimitive primitive;
			AddQuad(primitive, {-x, 0.0f, z}, {x, 0.0f, z}, {x, 0.0f, -z}, {-x, 0.0f, -z}, {0.0f, 1.0f, 0.0f});
			return Finish("Plane", std::move(primitive));
		}

		Mesh CreateSphere(float diameter)
		{
			const float radius = Extent(diameter) * 0.5f;
			constexpr int stacks = 32;
			constexpr int slices = 48;
			MeshPrimitive primitive;
			for (int stack = 0; stack < stacks; ++stack)
			{
				const float v0 = static_cast<float>(stack) / static_cast<float>(stacks);
				const float v1 = static_cast<float>(stack + 1) / static_cast<float>(stacks);
				const float phi0 = v0 * 3.14159265f;
				const float phi1 = v1 * 3.14159265f;
				for (int slice = 0; slice < slices; ++slice)
				{
					const float u0 = static_cast<float>(slice) / static_cast<float>(slices);
					const float u1 = static_cast<float>(slice + 1) / static_cast<float>(slices);
					const float theta0 = u0 * 6.2831853f;
					const float theta1 = u1 * 6.2831853f;
					const auto point = [&](float phi, float theta)
					{
						const Vector3 normal(std::sin(phi) * std::cos(theta), std::cos(phi),
											 std::sin(phi) * std::sin(theta));
						return MakeVertex(normal * radius, normal, Vector2(theta / 6.2831853f, phi / 3.14159265f));
					};
					const auto base = static_cast<std::uint32_t>(primitive.Vertices.size());
					primitive.Vertices.push_back(point(phi0, theta0));
					primitive.Vertices.push_back(point(phi0, theta1));
					primitive.Vertices.push_back(point(phi1, theta1));
					primitive.Vertices.push_back(point(phi1, theta0));
					if (stack != 0)
						AddTriangle(primitive, base, base + 1, base + 2);
					if (stack != stacks - 1)
						AddTriangle(primitive, base, base + 2, base + 3);
				}
			}
			return Finish("Sphere", std::move(primitive));
		}

	} // namespace

	Mesh CreatePrimitiveMesh(const PrimitiveComponent& primitive)
	{
		switch (primitive.Shape)
		{
			case PrimitiveShape::Sphere:
				return CreateSphere(primitive.Size.x);
			case PrimitiveShape::Plane:
				return CreatePlane(primitive.Size);
			case PrimitiveShape::Cube:
				return CreateCube(primitive.Size);
		}

		return CreateCube(primitive.Size);
	}

} // namespace Tension
