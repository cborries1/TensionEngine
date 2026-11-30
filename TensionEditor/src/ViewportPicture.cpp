#include "ViewportPicture.h"

#include "Tension/Math/Math.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O2")
#endif

namespace Tension::Editor
{

	namespace
	{

		struct Projected
		{
			float X = 0.0f;
			float Y = 0.0f;
			float InvW = 0.0f;
			bool Ok = false;
		};

		struct Shade
		{
			std::uint8_t R = 180;
			std::uint8_t G = 180;
			std::uint8_t B = 180;
		};

		Projected ProjectPoint(const Camera& camera, Vector3 world, std::uint32_t width, std::uint32_t height)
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
						int y, float invW, Shade shade, bool testDepth)
		{
			if (x < 0 || y < 0 || static_cast<std::uint32_t>(x) >= width || static_cast<std::uint32_t>(y) >= height)
				return;

			const std::size_t index = static_cast<std::size_t>(y) * width + static_cast<std::size_t>(x);
			if (testDepth && invW <= depth[index])
				return;

			if (testDepth)
				depth[index] = invW;
			std::uint8_t* pixel = rgba + index * 4;
			pixel[0] = shade.R;
			pixel[1] = shade.G;
			pixel[2] = shade.B;
			pixel[3] = 255;
		}

		void DrawLine(std::uint8_t* rgba, std::vector<float>& depth, std::uint32_t width, std::uint32_t height,
					  Projected from, Projected to, Shade shade, bool testDepth)
		{
			if (!from.Ok || !to.Ok)
				return;

			int x0 = static_cast<int>(std::lround(from.X));
			int y0 = static_cast<int>(std::lround(from.Y));
			const int x1 = static_cast<int>(std::lround(to.X));
			const int y1 = static_cast<int>(std::lround(to.Y));
			const int deltaX = std::abs(x1 - x0);
			const int deltaY = -std::abs(y1 - y0);
			const int stepX = x0 < x1 ? 1 : -1;
			const int stepY = y0 < y1 ? 1 : -1;
			int error = deltaX + deltaY;
			const int steps = std::max(deltaX, -deltaY);
			for (int step = 0; step <= steps; ++step)
			{
				const float t = steps == 0 ? 0.0f : static_cast<float>(step) / static_cast<float>(steps);
				const float invW = from.InvW + (to.InvW - from.InvW) * t;
				WritePixel(rgba, depth, width, height, x0, y0, invW, shade, testDepth);
				if (x0 == x1 && y0 == y1)
					break;

				const int twice = error * 2;
				if (twice >= deltaY)
				{
					error += deltaY;
					x0 += stepX;
				}
				if (twice <= deltaX)
				{
					error += deltaX;
					y0 += stepY;
				}
			}
		}

		float Edge(float ax, float ay, float bx, float by, float px, float py)
		{
			return (px - ax) * (by - ay) - (py - ay) * (bx - ax);
		}

		void DrawTriangle(std::uint8_t* rgba, std::vector<float>& depth, std::uint32_t width, std::uint32_t height,
						  Projected v0, Projected v1, Projected v2, Shade shade)
		{
			if (!v0.Ok || !v1.Ok || !v2.Ok)
				return;

			const float area = Edge(v0.X, v0.Y, v1.X, v1.Y, v2.X, v2.Y);
			if (std::abs(area) <= 1.0e-3f)
				return;

			const float minX = std::min(v0.X, std::min(v1.X, v2.X));
			const float minY = std::min(v0.Y, std::min(v1.Y, v2.Y));
			const float maxX = std::max(v0.X, std::max(v1.X, v2.X));
			const float maxY = std::max(v0.Y, std::max(v1.Y, v2.Y));
			const int x0 = std::max(0, static_cast<int>(std::floor(minX)));
			const int y0 = std::max(0, static_cast<int>(std::floor(minY)));
			const int x1 = std::min(static_cast<int>(width), static_cast<int>(std::ceil(maxX)));
			const int y1 = std::min(static_cast<int>(height), static_cast<int>(std::ceil(maxY)));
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
					WritePixel(rgba, depth, width, height, x, y, invW, shade, true);
				}
			}
		}

		struct PreviewLight
		{
			Vector3 Direction{0.0f, 1.0f, 0.0f};
			Vector3 Color{1.0f, 1.0f, 1.0f};
			float Intensity = 1.0f;
		};

		Shade ShadeSurface(Vector3 normal, const PreviewLight& light, Vector4 baseColor, Vector3 emissive)
		{
			const float lambert =
				std::max(0.0f, glm::dot(SafeNormalize(normal, Vector3(0.0f, 1.0f, 0.0f)), light.Direction));
			const float shade = 0.22f + 0.78f * lambert;
			const float intensity = std::max(light.Intensity, 0.0f);
			const Vector3 color = Vector3(baseColor) * light.Color * intensity * shade + emissive;
			Shade out;
			out.R = static_cast<std::uint8_t>(std::clamp(color.r, 0.0f, 1.0f) * 255.0f + 0.5f);
			out.G = static_cast<std::uint8_t>(std::clamp(color.g, 0.0f, 1.0f) * 255.0f + 0.5f);
			out.B = static_cast<std::uint8_t>(std::clamp(color.b, 0.0f, 1.0f) * 255.0f + 0.5f);
			return out;
		}

		void DrawWorldTriangle(const Camera& camera, std::uint8_t* rgba, std::vector<float>& depth, std::uint32_t width,
							   std::uint32_t height, Vector3 a, Vector3 b, Vector3 c, const PreviewLight& light,
							   Vector4 baseColor, Vector3 emissive)
		{
			const Vector3 normal = SafeNormalize(glm::cross(b - a, c - a), Vector3(0.0f, 1.0f, 0.0f));
			DrawTriangle(rgba, depth, width, height, ProjectPoint(camera, a, width, height),
						 ProjectPoint(camera, b, width, height), ProjectPoint(camera, c, width, height),
						 ShadeSurface(normal, light, baseColor, emissive));
		}

		void DrawPlaceholder(const Camera& camera, const TransformComponent& transform, bool selected,
							 std::uint8_t* rgba, std::vector<float>& depth, std::uint32_t width, std::uint32_t height,
							 const PreviewLight& light)
		{
			const Mat4 matrix = transform.GetMatrix();
			Vector3 corners[8];
			int corner = 0;
			const float signs[2] = {-0.25f, 0.25f};
			for (const float x : signs)
			{
				for (const float y : signs)
				{
					for (const float z : signs)
						corners[corner++] = Vector3(matrix * Vector4(x, y, z, 1.0f));
				}
			}

			const int faces[12][3] = {{0, 1, 3}, {0, 3, 2}, {4, 6, 7}, {4, 7, 5}, {0, 2, 6}, {0, 6, 4},
									  {1, 5, 7}, {1, 7, 3}, {0, 4, 5}, {0, 5, 1}, {2, 3, 7}, {2, 7, 6}};
			const Vector4 color = selected ? Vector4(0.93f, 0.72f, 0.28f, 1.0f) : Vector4(0.55f, 0.60f, 0.68f, 1.0f);
			for (const auto& face : faces)
				DrawWorldTriangle(camera, rgba, depth, width, height, corners[face[0]], corners[face[1]],
								  corners[face[2]], light, color, Vector3(0.0f));
		}

		std::size_t CountTriangles(const Mesh& mesh)
		{
			std::size_t count = 0;
			for (const MeshPrimitive& primitive : mesh.Primitives)
				count += primitive.Indices.size() / 3;
			return count;
		}

		void DrawBoundsBox(const Camera& camera, const Bounds& bounds, std::uint8_t* rgba, std::vector<float>& depth,
						   std::uint32_t width, std::uint32_t height, const PreviewLight& light, Vector4 baseColor,
						   Vector3 emissive)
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
				DrawWorldTriangle(camera, rgba, depth, width, height, corners[face[0]], corners[face[1]],
								  corners[face[2]], light, baseColor, emissive);
		}

		void DrawMesh(const Camera& camera, const Mesh& mesh, const Mat4& transform, std::uint8_t* rgba,
					  std::vector<float>& depth, std::uint32_t width, std::uint32_t height, const PreviewLight& light)
		{
			Vector4 baseColor(0.7f, 0.7f, 0.72f, 1.0f);
			Vector3 emissive(0.0f);
			if (!mesh.Primitives.empty() && !mesh.Materials.empty())
			{
				baseColor = mesh.Materials.front().BaseColorFactor;
				emissive = mesh.Materials.front().EmissiveFactor;
			}

			if (CountTriangles(mesh) > ViewportPicture::TriangleBudget)
			{
				DrawBoundsBox(camera, mesh.ComputeBounds(transform), rgba, depth, width, height, light, baseColor,
							  emissive);
				return;
			}

			for (const MeshPrimitive& primitive : mesh.Primitives)
			{
				if (primitive.MaterialIndex < mesh.Materials.size())
				{
					baseColor = mesh.Materials[primitive.MaterialIndex].BaseColorFactor;
					emissive = mesh.Materials[primitive.MaterialIndex].EmissiveFactor;
				}

				const Mat4 world = transform * primitive.LocalToWorld;
				const auto vertexCount = primitive.Vertices.size();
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
					DrawWorldTriangle(camera, rgba, depth, width, height, a, b, c, light, baseColor, emissive);
				}
			}
		}

		void DrawGrid(const Camera& camera, std::uint8_t* rgba, std::vector<float>& depth, std::uint32_t width,
					  std::uint32_t height)
		{
			const Shade minor{58, 62, 70};
			const Shade majorX{120, 70, 70};
			const Shade majorZ{70, 90, 130};
			for (int step = -16; step <= 16; ++step)
			{
				const float coordinate = static_cast<float>(step);
				const Shade shadeX = step == 0 ? majorZ : minor;
				const Shade shadeZ = step == 0 ? majorX : minor;
				DrawLine(rgba, depth, width, height,
						 ProjectPoint(camera, Vector3(-16.0f, 0.0f, coordinate), width, height),
						 ProjectPoint(camera, Vector3(16.0f, 0.0f, coordinate), width, height), shadeX, true);
				DrawLine(rgba, depth, width, height,
						 ProjectPoint(camera, Vector3(coordinate, 0.0f, -16.0f), width, height),
						 ProjectPoint(camera, Vector3(coordinate, 0.0f, 16.0f), width, height), shadeZ, true);
			}
		}

		Vector3 AxisVector(GizmoAxis axis)
		{
			switch (axis)
			{
				case GizmoAxis::X:
					return Vector3(1.0f, 0.0f, 0.0f);
				case GizmoAxis::Y:
					return Vector3(0.0f, 1.0f, 0.0f);
				case GizmoAxis::Z:
					return Vector3(0.0f, 0.0f, 1.0f);
			}
			return Vector3(1.0f, 0.0f, 0.0f);
		}

		Shade AxisShade(GizmoAxis axis)
		{
			switch (axis)
			{
				case GizmoAxis::X:
					return Shade{220, 70, 60};
				case GizmoAxis::Y:
					return Shade{90, 190, 80};
				case GizmoAxis::Z:
					return Shade{70, 130, 230};
			}
			return Shade{220, 70, 60};
		}

		void DrawThickLine(const Camera& camera, std::uint8_t* rgba, std::vector<float>& depth, std::uint32_t width,
						   std::uint32_t height, Vector3 from, Vector3 to, Shade shade)
		{
			Projected a = ProjectPoint(camera, from, width, height);
			Projected b = ProjectPoint(camera, to, width, height);
			DrawLine(rgba, depth, width, height, a, b, shade, false);
			a.X += 1.0f;
			b.X += 1.0f;
			DrawLine(rgba, depth, width, height, a, b, shade, false);
			a.X -= 1.0f;
			b.X -= 1.0f;
			a.Y += 1.0f;
			b.Y += 1.0f;
			DrawLine(rgba, depth, width, height, a, b, shade, false);
		}

		void DrawSelection(const Camera& camera, const Bounds& bounds, std::uint8_t* rgba, std::vector<float>& depth,
						   std::uint32_t width, std::uint32_t height)
		{
			if (!bounds.Valid)
				return;

			const Shade shade{240, 196, 64};
			const Vector3 minimum = bounds.Min;
			const Vector3 maximum = bounds.Max;
			const Vector3 corners[8] = {
				{minimum.x, minimum.y, minimum.z}, {maximum.x, minimum.y, minimum.z}, {maximum.x, maximum.y, minimum.z},
				{minimum.x, maximum.y, minimum.z}, {minimum.x, minimum.y, maximum.z}, {maximum.x, minimum.y, maximum.z},
				{maximum.x, maximum.y, maximum.z}, {minimum.x, maximum.y, maximum.z},
			};
			const int edges[12][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6},
									  {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
			for (const auto& edge : edges)
			{
				DrawLine(rgba, depth, width, height, ProjectPoint(camera, corners[edge[0]], width, height),
						 ProjectPoint(camera, corners[edge[1]], width, height), shade, false);
			}
		}

		void DrawMarker(const Camera& camera, std::uint8_t* rgba, std::vector<float>& depth, std::uint32_t width,
						std::uint32_t height, Vector3 center, float half, Shade shade)
		{
			const Vector3 corners[8] = {
				center + Vector3(-half, -half, -half), center + Vector3(half, -half, -half),
				center + Vector3(half, half, -half),   center + Vector3(-half, half, -half),
				center + Vector3(-half, -half, half),  center + Vector3(half, -half, half),
				center + Vector3(half, half, half),	   center + Vector3(-half, half, half),
			};
			const int edges[12][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6},
									  {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
			for (const auto& edge : edges)
				DrawThickLine(camera, rgba, depth, width, height, corners[edge[0]], corners[edge[1]], shade);
		}

		void DrawGizmo(const EditorViewport& viewport, const Scene& scene, std::uint8_t* rgba,
					   std::vector<float>& depth, std::uint32_t width, std::uint32_t height)
		{
			if (!scene.IsAlive(viewport.GetSelection()))
				return;

			const Vector3 origin = scene.GetTranslation(viewport.GetSelection());
			const float length = viewport.GizmoLength(scene);
			const Camera& camera = viewport.GetViewCamera();
			const GizmoAxis axes[] = {GizmoAxis::X, GizmoAxis::Y, GizmoAxis::Z};
			if (viewport.GetTool() == ViewportTool::Rotate)
			{
				constexpr int segments = 48;
				for (const GizmoAxis axis : axes)
				{
					const Vector3 normal = AxisVector(axis);
					Vector3 tangent = std::abs(normal.y) > 0.9f ? Vector3(1.0f, 0.0f, 0.0f) : Vector3(0.0f, 1.0f, 0.0f);
					tangent = SafeNormalize(glm::cross(normal, tangent), Vector3(1.0f, 0.0f, 0.0f));
					const Vector3 bitangent = glm::cross(normal, tangent);
					Vector3 previous = origin + tangent * length;
					for (int step = 1; step <= segments; ++step)
					{
						const float angle = (static_cast<float>(step) / static_cast<float>(segments)) * TwoPi;
						const Vector3 next =
							origin + (tangent * std::cos(angle) + bitangent * std::sin(angle)) * length;
						DrawThickLine(camera, rgba, depth, width, height, previous, next, AxisShade(axis));
						previous = next;
					}
				}
				return;
			}

			for (const GizmoAxis axis : axes)
			{
				const Vector3 end = origin + AxisVector(axis) * length;
				DrawThickLine(camera, rgba, depth, width, height, origin, end, AxisShade(axis));
				if (viewport.GetTool() == ViewportTool::Scale)
					DrawMarker(camera, rgba, depth, width, height, end, length * 0.08f, AxisShade(axis));
			}
		}

		bool HasDrawableMesh(const Scene& scene, Entity entity)
		{
			const MeshComponent* mesh = scene.TryGetComponent<MeshComponent>(entity);
			return mesh != nullptr && !mesh->AssetPath.empty();
		}

	} // namespace

	void ViewportPicture::Draw(const EditorViewport& viewport, const Scene& scene, const RenderWorld& world,
							   std::uint8_t* rgba, std::uint32_t width, std::uint32_t height, const Bounds* selection)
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

		std::vector<float> depth(pixelCount, 0.0f);
		const Camera& camera = viewport.GetViewCamera();
		if (!camera.IsValid())
			return;

		DrawGrid(camera, rgba, depth, width, height);
		PreviewLight light;
		light.Direction = SafeNormalize(-world.Sun.Direction, Vector3(0.3f, 1.0f, 0.2f));
		light.Color = world.Sun.Color;
		light.Intensity = world.Sun.Intensity;
		for (const RenderInstance& instance : world.Instances)
		{
			if (instance.Geometry == nullptr)
				continue;
			DrawMesh(camera, *instance.Geometry, instance.Transform, rgba, depth, width, height, light);
		}

		for (const Entity entity : scene.GetEntities())
		{
			if (scene.IsPrefab(entity) || HasDrawableMesh(scene, entity) ||
				scene.HasComponent<PrimitiveComponent>(entity))
				continue;
			const TransformComponent* transform = scene.TryGetComponent<TransformComponent>(entity);
			if (transform == nullptr)
				continue;
			DrawPlaceholder(camera, *transform, entity == viewport.GetSelection(), rgba, depth, width, height, light);
		}

		if (selection != nullptr && camera.IsValid())
			DrawSelection(camera, *selection, rgba, depth, width, height);
		DrawGizmo(viewport, scene, rgba, depth, width, height);
	}

	void ViewportPicture::Compose(const EditorViewport& viewport, const Scene& scene, const RenderWorld& world,
								  std::uint8_t* rgba, std::uint32_t width, std::uint32_t height,
								  const Bounds* selection, const std::uint8_t* rendererImage)
	{
		if (rgba == nullptr || width == 0 || height == 0)
			return;

		if (rendererImage != nullptr)
		{
			std::memcpy(rgba, rendererImage, static_cast<std::size_t>(width) * height * 4);
			DrawOverlay(viewport, scene, rgba, width, height, world.Instances.empty(), selection);
			return;
		}

		Draw(viewport, scene, world, rgba, width, height, selection);
	}

	void ViewportPicture::DrawOverlay(const EditorViewport& viewport, const Scene& scene, std::uint8_t* rgba,
									  std::uint32_t width, std::uint32_t height, bool grid, const Bounds* selection)
	{
		if (rgba == nullptr || width == 0 || height == 0)
			return;

		std::vector<float> depth(static_cast<std::size_t>(width) * height, 0.0f);
		if (grid && viewport.GetViewCamera().IsValid())
			DrawGrid(viewport.GetViewCamera(), rgba, depth, width, height);
		if (selection != nullptr && viewport.GetViewCamera().IsValid())
			DrawSelection(viewport.GetViewCamera(), *selection, rgba, depth, width, height);
		DrawGizmo(viewport, scene, rgba, depth, width, height);
	}

} // namespace Tension::Editor
