#include "Tension/Renderer/Mesh.h"

#include <atomic>
#include <cmath>
#include <cstddef>

namespace Tension
{

	static_assert(sizeof(MeshVertex) == 48, "MeshVertex is the GPU vertex stride");
	static_assert(offsetof(MeshVertex, Normal) == 12, "Normal follows a packed vec3 position");
	static_assert(offsetof(MeshVertex, Tangent) == 24, "Tangent follows a packed vec3 normal");
	static_assert(offsetof(MeshVertex, TexCoord) == 40, "TexCoord follows a packed vec4 tangent");

	std::uint64_t NextAssetRevision()
	{
		static std::atomic<std::uint64_t> s_Revision{0};
		return ++s_Revision;
	}

	Bounds Mesh::ComputeBounds(const Mat4& instanceTransform) const
	{
		Bounds bounds;
		for (const MeshPrimitive& primitive : Primitives)
		{
			const Mat4 transform = instanceTransform * primitive.LocalToWorld;
			for (const MeshVertex& vertex : primitive.Vertices)
			{
				const Vector4 world = transform * Vector4(vertex.Position, 1.0f);
				bounds.Expand(Vector3(world));
			}
		}

		return bounds;
	}

	void GenerateTangents(MeshPrimitive& primitive)
	{
		std::vector<Vector3> tangents(primitive.Vertices.size(), Vector3(0.0f));
		std::vector<Vector3> bitangents(primitive.Vertices.size(), Vector3(0.0f));

		for (std::size_t index = 0; index + 2 < primitive.Indices.size(); index += 3)
		{
			const std::uint32_t i0 = primitive.Indices[index];
			const std::uint32_t i1 = primitive.Indices[index + 1];
			const std::uint32_t i2 = primitive.Indices[index + 2];
			if (i0 >= primitive.Vertices.size() || i1 >= primitive.Vertices.size() || i2 >= primitive.Vertices.size())
				continue;

			const Vector3& p0 = primitive.Vertices[i0].Position;
			const Vector3& p1 = primitive.Vertices[i1].Position;
			const Vector3& p2 = primitive.Vertices[i2].Position;
			const Vector2& w0 = primitive.Vertices[i0].TexCoord;
			const Vector2& w1 = primitive.Vertices[i1].TexCoord;
			const Vector2& w2 = primitive.Vertices[i2].TexCoord;
			const Vector3 edge1 = p1 - p0;
			const Vector3 edge2 = p2 - p0;
			const Vector2 delta1 = w1 - w0;
			const Vector2 delta2 = w2 - w0;
			const float determinant = delta1.x * delta2.y - delta2.x * delta1.y;
			if (std::abs(determinant) <= 1.0e-8f)
				continue;

			const float factor = 1.0f / determinant;
			const Vector3 tangent = factor * (edge1 * delta2.y - edge2 * delta1.y);
			const Vector3 bitangent = factor * (edge2 * delta1.x - edge1 * delta2.x);
			tangents[i0] += tangent;
			tangents[i1] += tangent;
			tangents[i2] += tangent;
			bitangents[i0] += bitangent;
			bitangents[i1] += bitangent;
			bitangents[i2] += bitangent;
		}

		for (std::size_t index = 0; index < primitive.Vertices.size(); ++index)
		{
			MeshVertex& vertex = primitive.Vertices[index];
			const Vector3 normal = SafeNormalize(vertex.Normal, Vector3(0.0f, 1.0f, 0.0f));
			Vector3 tangent = tangents[index];
			if (glm::length(tangent) <= 1.0e-8f)
				tangent = SafeNormalize(glm::cross(Vector3(0.0f, 1.0f, 0.0f), normal), Vector3(1.0f, 0.0f, 0.0f));

			tangent = SafeNormalize(tangent - normal * glm::dot(normal, tangent), Vector3(1.0f, 0.0f, 0.0f));
			const float handedness = glm::dot(glm::cross(normal, tangent), bitangents[index]) < 0.0f ? -1.0f : 1.0f;
			vertex.Normal = normal;
			vertex.Tangent = Vector4(tangent, handedness);
		}
	}

} // namespace Tension
