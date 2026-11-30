#include "Tension/Renderer/ScenePicture.h"

#include "Tension/Math/Math.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace Tension
{

	namespace
	{

		constexpr std::uint8_t ClearR = 24;
		constexpr std::uint8_t ClearG = 26;
		constexpr std::uint8_t ClearB = 32;

		struct Projected
		{
			float X = 0.0f;
			float Y = 0.0f;
			float InvW = 0.0f;
			bool Ok = false;
		};

		Projected Project(const Camera& camera, Vector3 world, std::uint32_t width, std::uint32_t height)
		{
			Projected projected;
			const Vector4 clip = camera.Projection() * camera.View() * Vector4(world, 1.0f);
			if (clip.w <= 0.05f)
				return projected;

			const Vector3 ndc = Vector3(clip) / clip.w;
			projected.X = (ndc.x * 0.5f + 0.5f) * static_cast<float>(width);
			projected.Y = (1.0f - (ndc.y * 0.5f + 0.5f)) * static_cast<float>(height);
			projected.InvW = 1.0f / clip.w;
			projected.Ok = std::isfinite(projected.X) && std::isfinite(projected.Y) && std::isfinite(projected.InvW);
			return projected;
		}

		void WritePixel(std::uint8_t* rgba, std::vector<float>& depth, std::uint32_t width, std::uint32_t height, int x,
						int y, float invW, std::uint8_t r, std::uint8_t g, std::uint8_t b)
		{
			if (x < 0 || y < 0 || static_cast<std::uint32_t>(x) >= width || static_cast<std::uint32_t>(y) >= height)
				return;

			const std::size_t index = static_cast<std::size_t>(y) * width + static_cast<std::size_t>(x);
			if (invW <= depth[index])
				return;

			depth[index] = invW;
			std::uint8_t* pixel = rgba + index * 4;
			pixel[0] = r;
			pixel[1] = g;
			pixel[2] = b;
			pixel[3] = 255;
		}

		float Edge(float ax, float ay, float bx, float by, float px, float py)
		{
			return (px - ax) * (by - ay) - (py - ay) * (bx - ax);
		}

		void DrawTriangle(std::uint8_t* rgba, std::vector<float>& depth, std::uint32_t width, std::uint32_t height,
						  Projected v0, Projected v1, Projected v2, std::uint8_t r, std::uint8_t g, std::uint8_t b)
		{
			if (!v0.Ok || !v1.Ok || !v2.Ok)
				return;

			const float area = Edge(v0.X, v0.Y, v1.X, v1.Y, v2.X, v2.Y);
			if (std::abs(area) <= 1.0e-3f)
				return;

			const int x0 = std::max(0, static_cast<int>(std::floor(std::min(v0.X, std::min(v1.X, v2.X)))));
			const int y0 = std::max(0, static_cast<int>(std::floor(std::min(v0.Y, std::min(v1.Y, v2.Y)))));
			const int x1 =
				std::min(static_cast<int>(width), static_cast<int>(std::ceil(std::max(v0.X, std::max(v1.X, v2.X)))));
			const int y1 =
				std::min(static_cast<int>(height), static_cast<int>(std::ceil(std::max(v0.Y, std::max(v1.Y, v2.Y)))));
			for (int y = y0; y < y1; ++y)
			{
				for (int x = x0; x < x1; ++x)
				{
					const float px = static_cast<float>(x) + 0.5f;
					const float py = static_cast<float>(y) + 0.5f;
					const float w0 = Edge(v1.X, v1.Y, v2.X, v2.Y, px, py) / area;
					const float w1 = Edge(v2.X, v2.Y, v0.X, v0.Y, px, py) / area;
					const float w2 = Edge(v0.X, v0.Y, v1.X, v1.Y, px, py) / area;
					if (w0 < 0.0f || w1 < 0.0f || w2 < 0.0f)
						continue;

					const float invW = w0 * v0.InvW + w1 * v1.InvW + w2 * v2.InvW;
					WritePixel(rgba, depth, width, height, x, y, invW, r, g, b);
				}
			}
		}

		void DrawBounds(const Camera& camera, const Bounds& bounds, std::uint8_t* rgba, std::vector<float>& depth,
						std::uint32_t width, std::uint32_t height, Vector3 light, Vector4 color)
		{
			if (!bounds.Valid)
				return;

			const Vector3 minimum = bounds.Min;
			const Vector3 maximum = bounds.Max;
			const Vector3 corners[8] = {
				{minimum.x, minimum.y, minimum.z}, {maximum.x, minimum.y, minimum.z}, {maximum.x, maximum.y, minimum.z},
				{minimum.x, maximum.y, minimum.z}, {minimum.x, minimum.y, maximum.z}, {maximum.x, minimum.y, maximum.z},
				{maximum.x, maximum.y, maximum.z}, {minimum.x, maximum.y, maximum.z},
			};
			const int faces[12][3] = {{0, 1, 3}, {0, 3, 2}, {4, 6, 7}, {4, 7, 5}, {0, 2, 6}, {0, 6, 4},
									  {1, 5, 7}, {1, 7, 3}, {0, 4, 5}, {0, 5, 1}, {2, 3, 7}, {2, 7, 6}};
			for (const auto& face : faces)
			{
				const Vector3 a = corners[face[0]];
				const Vector3 b = corners[face[1]];
				const Vector3 c = corners[face[2]];
				const Vector3 normal = SafeNormalize(glm::cross(b - a, c - a), Vector3(0.0f, 1.0f, 0.0f));
				const float lambert = std::max(0.0f, glm::dot(normal, light));
				const float shade = 0.25f + 0.75f * lambert;
				const auto channel = [shade](float value)
				{ return static_cast<std::uint8_t>(std::clamp(value * shade, 0.0f, 1.0f) * 255.0f + 0.5f); };
				DrawTriangle(rgba, depth, width, height, Project(camera, a, width, height),
							 Project(camera, b, width, height), Project(camera, c, width, height), channel(color.r),
							 channel(color.g), channel(color.b));
			}
		}

		std::size_t CountTriangles(const Mesh& mesh)
		{
			std::size_t count = 0;
			for (const MeshPrimitive& primitive : mesh.Primitives)
				count += primitive.Indices.size() / 3;
			return count;
		}

		void DrawWorldTriangle(const Camera& camera, std::uint8_t* rgba, std::vector<float>& depth, std::uint32_t width,
							   std::uint32_t height, Vector3 a, Vector3 b, Vector3 c, Vector3 light, Vector4 color)
		{
			const Vector3 normal = SafeNormalize(glm::cross(b - a, c - a), Vector3(0.0f, 1.0f, 0.0f));
			const float lambert = std::max(0.0f, glm::dot(normal, light));
			const float shade = 0.25f + 0.75f * lambert;
			const auto channel = [shade](float value)
			{ return static_cast<std::uint8_t>(std::clamp(value * shade, 0.0f, 1.0f) * 255.0f + 0.5f); };
			DrawTriangle(rgba, depth, width, height, Project(camera, a, width, height),
						 Project(camera, b, width, height), Project(camera, c, width, height), channel(color.r),
						 channel(color.g), channel(color.b));
		}

		void DrawMesh(const Camera& camera, const Mesh& mesh, const Mat4& transform, std::uint8_t* rgba,
					  std::vector<float>& depth, std::uint32_t width, std::uint32_t height, Vector3 light)
		{
			Vector4 color(0.72f, 0.74f, 0.78f, 1.0f);
			if (!mesh.Materials.empty())
				color = mesh.Materials.front().BaseColorFactor;
			if (CountTriangles(mesh) > ScenePictureTriangleBudget)
			{
				DrawBounds(camera, mesh.ComputeBounds(transform), rgba, depth, width, height, light, color);
				return;
			}

			for (const MeshPrimitive& primitive : mesh.Primitives)
			{
				if (primitive.MaterialIndex < mesh.Materials.size())
					color = mesh.Materials[primitive.MaterialIndex].BaseColorFactor;

				const Mat4 world = transform * primitive.LocalToWorld;
				const std::size_t vertexCount = primitive.Vertices.size();
				for (std::size_t index = 0; index + 2 < primitive.Indices.size(); index += 3)
				{
					const std::uint32_t i0 = primitive.Indices[index];
					const std::uint32_t i1 = primitive.Indices[index + 1];
					const std::uint32_t i2 = primitive.Indices[index + 2];
					if (i0 >= vertexCount || i1 >= vertexCount || i2 >= vertexCount)
						continue;

					const Vector3 a = Vector3(world * Vector4(primitive.Vertices[i0].Position, 1.0f));
					const Vector3 b = Vector3(world * Vector4(primitive.Vertices[i1].Position, 1.0f));
					const Vector3 c = Vector3(world * Vector4(primitive.Vertices[i2].Position, 1.0f));
					DrawWorldTriangle(camera, rgba, depth, width, height, a, b, c, light, color);
				}
			}
		}

	} // namespace

	void RasterizeScenePicture(const RenderWorld& world, std::uint8_t* rgba, std::uint32_t width, std::uint32_t height)
	{
		if (rgba == nullptr || width == 0 || height == 0)
			return;

		const std::size_t pixelCount = static_cast<std::size_t>(width) * height;
		for (std::size_t index = 0; index < pixelCount; ++index)
		{
			std::uint8_t* pixel = rgba + index * 4;
			pixel[0] = ClearR;
			pixel[1] = ClearG;
			pixel[2] = ClearB;
			pixel[3] = 255;
		}

		if (!world.SceneCamera.IsValid())
			return;

		std::vector<float> depth(pixelCount, 0.0f);
		const Vector3 light = SafeNormalize(-world.Sun.Direction, Vector3(0.3f, 1.0f, 0.2f));
		for (const RenderInstance& instance : world.Instances)
		{
			if (instance.Geometry == nullptr)
				continue;

			DrawMesh(world.SceneCamera, *instance.Geometry, instance.Transform, rgba, depth, width, height, light);
		}
	}

} // namespace Tension
