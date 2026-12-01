#include "EditorViewport.h"

#include "Tension/Math/Math.h"
#include "Tension/Scene/SceneView.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Tension::Editor
{

	namespace
	{

		constexpr float kOrbitRadiansPerPixel = 0.006f;
		constexpr float kMarkerRadius = 0.35f;

		bool RayBounds(Vector3 origin, Vector3 direction, const Bounds& bounds, float& distance)
		{
			if (!bounds.Valid)
				return false;

			float tMin = 0.0f;
			float tMax = std::numeric_limits<float>::max();
			for (int axis = 0; axis < 3; ++axis)
			{
				if (std::abs(direction[axis]) < 1.0e-8f)
				{
					if (origin[axis] < bounds.Min[axis] || origin[axis] > bounds.Max[axis])
						return false;
					continue;
				}

				const float inverse = 1.0f / direction[axis];
				float enter = (bounds.Min[axis] - origin[axis]) * inverse;
				float exit = (bounds.Max[axis] - origin[axis]) * inverse;
				if (enter > exit)
					std::swap(enter, exit);
				tMin = std::max(tMin, enter);
				tMax = std::min(tMax, exit);
				if (tMin > tMax)
					return false;
			}

			distance = tMin;
			return true;
		}

		// Möller-Trumbore. Both faces count, so the back of a plane can still be clicked.
		bool RayTriangle(Vector3 origin, Vector3 direction, Vector3 a, Vector3 b, Vector3 c, float& distance)
		{
			const Vector3 edge1 = b - a;
			const Vector3 edge2 = c - a;
			const Vector3 p = glm::cross(direction, edge2);
			const float determinant = glm::dot(edge1, p);
			if (std::abs(determinant) < 1.0e-12f)
				return false;

			const float inverse = 1.0f / determinant;
			const Vector3 t = origin - a;
			const float u = glm::dot(t, p) * inverse;
			if (u < 0.0f || u > 1.0f)
				return false;
			const Vector3 q = glm::cross(t, edge1);
			const float v = glm::dot(direction, q) * inverse;
			if (v < 0.0f || u + v > 1.0f)
				return false;
			const float hit = glm::dot(edge2, q) * inverse;
			if (hit <= 0.0f)
				return false;
			distance = hit;
			return true;
		}

		bool RaySphere(Vector3 origin, Vector3 direction, Vector3 center, float radius, float& distance)
		{
			const Vector3 offset = origin - center;
			const float b = glm::dot(offset, direction);
			const float c = glm::dot(offset, offset) - radius * radius;
			const float discriminant = b * b - c;
			if (discriminant < 0.0f)
				return false;
			const float hit = -b - std::sqrt(discriminant);
			if (hit < 0.0f)
				return false;
			distance = hit;
			return true;
		}

		Bounds MarkerBounds(Vector3 position)
		{
			Bounds bounds;
			bounds.Expand(position - Vector3(kMarkerRadius));
			bounds.Expand(position + Vector3(kMarkerRadius));
			return bounds;
		}

	} // namespace

	EditorViewport::EditorViewport()
	{
		m_Camera.SetPerspective(Pi / 3.0f, static_cast<float>(m_Width) / static_cast<float>(m_Height), 0.05f, 1000.0f);
		LookFrom(Vector3(6.0f, 4.5f, 8.0f), Vector3(0.0f, 0.5f, 0.0f));
	}

	void EditorViewport::UpdateCamera()
	{
		m_Pitch = std::clamp(m_Pitch, -1.55f, 1.55f);
		m_Distance = std::clamp(m_Distance, 0.05f, 2000.0f);
		const float cosPitch = std::cos(m_Pitch);
		const Vector3 offset(m_Distance * cosPitch * std::sin(m_Yaw), m_Distance * std::sin(m_Pitch),
							 m_Distance * cosPitch * std::cos(m_Yaw));
		m_Camera.LookAt(m_Pivot + offset, m_Pivot, Vector3(0.0f, 1.0f, 0.0f));
	}

	void EditorViewport::SetSize(std::uint32_t width, std::uint32_t height)
	{
		if (width == 0 || height == 0)
			return;

		m_Width = width;
		m_Height = height;
		m_Camera.SetPerspective(m_Camera.FovY(), static_cast<float>(width) / static_cast<float>(height),
								m_Camera.NearPlane(), m_Camera.FarPlane());
	}

	void EditorViewport::SetAssetRoot(const std::filesystem::path& root)
	{
		m_AssetRoot = root;
	}

	void EditorViewport::SetPlayCamera(const Camera& camera)
	{
		m_PlayCamera = camera;
	}

	void EditorViewport::ClearPlayCamera()
	{
		m_PlayCamera.reset();
	}

	void EditorViewport::Orbit(float deltaX, float deltaY)
	{
		m_Yaw -= deltaX * kOrbitRadiansPerPixel;
		m_Pitch += deltaY * kOrbitRadiansPerPixel;
		UpdateCamera();
	}

	void EditorViewport::Pan(float deltaX, float deltaY)
	{
		// One pixel moves the pivot by the world size of a pixel at the pivot's depth.
		const float worldPerPixel =
			2.0f * m_Distance * std::tan(m_Camera.FovY() * 0.5f) / static_cast<float>(std::max(m_Height, 1u));
		const Mat4 inverseView = glm::inverse(m_Camera.View());
		const Vector3 right(inverseView[0]);
		const Vector3 up(inverseView[1]);
		m_Pivot += (-right * deltaX + up * deltaY) * worldPerPixel;
		UpdateCamera();
	}

	void EditorViewport::Zoom(float steps)
	{
		m_Distance *= std::pow(0.85f, steps);
		UpdateCamera();
	}

	void EditorViewport::Look(float deltaX, float deltaY)
	{
		const Vector3 eye = m_Camera.Position();
		m_Yaw -= deltaX * kOrbitRadiansPerPixel;
		m_Pitch += deltaY * kOrbitRadiansPerPixel;
		m_Pitch = std::clamp(m_Pitch, -1.55f, 1.55f);
		const float cosPitch = std::cos(m_Pitch);
		const Vector3 offset(m_Distance * cosPitch * std::sin(m_Yaw), m_Distance * std::sin(m_Pitch),
							 m_Distance * cosPitch * std::cos(m_Yaw));
		m_Pivot = eye - offset;
		UpdateCamera();
	}

	void EditorViewport::Fly(Vector3 direction, float seconds, bool fast)
	{
		if (glm::length(direction) < 1.0e-6f)
			return;

		const Mat4 inverseView = glm::inverse(m_Camera.View());
		const Vector3 right(inverseView[0]);
		const Vector3 forward = -Vector3(inverseView[2]);
		const Vector3 move =
			glm::normalize(right * direction.x + Vector3(0.0f, 1.0f, 0.0f) * direction.y + forward * direction.z);
		m_Pivot += move * m_FlySpeed * (fast ? 3.0f : 1.0f) * seconds;
		UpdateCamera();
	}

	void EditorViewport::SetFlySpeed(float speed)
	{
		m_FlySpeed = std::clamp(speed, 0.1f, 500.0f);
	}

	void EditorViewport::LookFrom(Vector3 eye, Vector3 target)
	{
		const Vector3 offset = eye - target;
		m_Distance = std::max(glm::length(offset), 0.05f);
		m_Pivot = target;
		m_Pitch = std::asin(std::clamp(offset.y / m_Distance, -1.0f, 1.0f));
		m_Yaw = std::atan2(offset.x, offset.z);
		UpdateCamera();
	}

	void EditorViewport::Select(Entity entity)
	{
		m_Selection = entity;
	}

	void EditorViewport::ClearSelection()
	{
		m_Selection = {};
	}

	const Mesh* EditorViewport::MeshFor(const Scene& scene, MeshLibrary& meshes, Entity entity) const
	{
		if (const PrimitiveComponent* primitive = scene.TryGetComponent<PrimitiveComponent>(entity))
			return meshes.Shape(*primitive);
		if (const MeshComponent* component = scene.TryGetComponent<MeshComponent>(entity))
		{
			const std::filesystem::path path = ResolveSceneAsset(component->AssetPath, m_AssetRoot);
			if (path.empty())
				return nullptr;
			std::string error;
			return meshes.Load(path, error);
		}
		return nullptr;
	}

	Bounds EditorViewport::WorldBounds(const Scene& scene, MeshLibrary& meshes, Entity entity) const
	{
		Bounds bounds;
		if (!scene.IsAlive(entity))
			return bounds;

		std::vector<Entity> pending{entity};
		while (!pending.empty())
		{
			const Entity current = pending.back();
			pending.pop_back();
			for (const Entity child : scene.GetChildren(current))
				pending.push_back(child);

			const TransformComponent* transform = scene.TryGetComponent<TransformComponent>(current);
			if (transform == nullptr)
				continue;
			if (const Mesh* mesh = MeshFor(scene, meshes, current))
				bounds.Expand(mesh->ComputeBounds(transform->GetMatrix()));
			else
				bounds.Expand(MarkerBounds(transform->Translation));
		}
		return bounds;
	}

	void EditorViewport::FrameSelection(const Scene& scene, MeshLibrary& meshes)
	{
		const Bounds bounds = WorldBounds(scene, meshes, m_Selection);
		if (!bounds.Valid)
			return;

		const float radius = std::max(glm::length(bounds.Size()) * 0.5f, 0.25f);
		m_Pivot = bounds.Center();
		m_Distance = radius / std::sin(m_Camera.FovY() * 0.5f) * 1.2f;
		UpdateCamera();
	}

	ViewportRay EditorViewport::RayAt(float x, float y) const
	{
		ViewportRay ray;
		GetViewCamera().ScreenPointToRay(x, y, static_cast<float>(m_Width), static_cast<float>(m_Height), ray.Origin,
										 ray.Direction);
		return ray;
	}

	std::optional<Entity> EditorViewport::Pick(const Scene& scene, MeshLibrary& meshes, const ViewportRay& ray) const
	{
		std::optional<Entity> nearest;
		float nearestDistance = std::numeric_limits<float>::max();

		for (const Entity entity : scene.GetEntities())
		{
			if (scene.IsPrefab(entity))
				continue;
			const TransformComponent* transform = scene.TryGetComponent<TransformComponent>(entity);
			if (transform == nullptr)
				continue;

			const Mesh* mesh = MeshFor(scene, meshes, entity);
			if (mesh == nullptr)
			{
				float distance = 0.0f;
				if (RaySphere(ray.Origin, ray.Direction, transform->Translation, kMarkerRadius, distance) &&
					distance < nearestDistance)
				{
					nearestDistance = distance;
					nearest = entity;
				}
				continue;
			}

			const Mat4 entityMatrix = transform->GetMatrix();
			for (const MeshPrimitive& primitive : mesh->Primitives)
			{
				const Mat4 toWorld = entityMatrix * primitive.LocalToWorld;
				const Mat4 toLocal = glm::inverse(toWorld);
				const Vector3 origin = Vector3(toLocal * Vector4(ray.Origin, 1.0f));
				const Vector3 direction = Vector3(toLocal * Vector4(ray.Direction, 0.0f));

				Bounds local;
				for (const MeshVertex& vertex : primitive.Vertices)
					local.Expand(vertex.Position);
				float boxDistance = 0.0f;
				if (!RayBounds(origin, direction, local, boxDistance))
					continue;

				for (std::size_t index = 0; index + 2 < primitive.Indices.size(); index += 3)
				{
					const std::uint32_t i0 = primitive.Indices[index];
					const std::uint32_t i1 = primitive.Indices[index + 1];
					const std::uint32_t i2 = primitive.Indices[index + 2];
					if (i0 >= primitive.Vertices.size() || i1 >= primitive.Vertices.size() ||
						i2 >= primitive.Vertices.size())
						continue;

					float hit = 0.0f;
					if (!RayTriangle(origin, direction, primitive.Vertices[i0].Position,
									 primitive.Vertices[i1].Position, primitive.Vertices[i2].Position, hit))
						continue;

					// The local hit parameter is not a world distance under scale. Measure in world space.
					const Vector3 localPoint = origin + direction * hit;
					const float distance = glm::length(Vector3(toWorld * Vector4(localPoint, 1.0f)) - ray.Origin);
					if (distance < nearestDistance)
					{
						nearestDistance = distance;
						nearest = entity;
					}
				}
			}
		}
		return nearest;
	}

} // namespace Tension::Editor
