#include "EditorViewport.h"

#include "Tension/Math/Math.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Tension::Editor
{

	namespace
	{

		float PickRadius(float axisLength)
		{
			return axisLength * (MeshGizmo::DefaultPickRadius / MeshGizmo::DefaultAxisLength);
		}

		bool RayBounds(Vector3 origin, Vector3 direction, const Bounds& bounds, float& distance)
		{
			if (!bounds.Valid)
				return false;

			float tMin = 0.0f;
			float tMax = std::numeric_limits<float>::max();
			const float originAxis[3] = {origin.x, origin.y, origin.z};
			const float directionAxis[3] = {direction.x, direction.y, direction.z};
			const float minimum[3] = {bounds.Min.x, bounds.Min.y, bounds.Min.z};
			const float maximum[3] = {bounds.Max.x, bounds.Max.y, bounds.Max.z};
			for (int axis = 0; axis < 3; ++axis)
			{
				if (std::abs(directionAxis[axis]) < 1.0e-8f)
				{
					if (originAxis[axis] < minimum[axis] || originAxis[axis] > maximum[axis])
						return false;
					continue;
				}

				const float inverse = 1.0f / directionAxis[axis];
				float enter = (minimum[axis] - originAxis[axis]) * inverse;
				float exit = (maximum[axis] - originAxis[axis]) * inverse;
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

		Bounds PlaceholderBounds(const TransformComponent& transform)
		{
			Bounds bounds;
			const Mat4 matrix = transform.GetMatrix();
			const float extent = 0.25f;
			const float signs[2] = {-1.0f, 1.0f};
			for (const float x : signs)
			{
				for (const float y : signs)
				{
					for (const float z : signs)
					{
						const Vector4 corner = matrix * Vector4(x * extent, y * extent, z * extent, 1.0f);
						bounds.Expand(Vector3(corner));
					}
				}
			}
			return bounds;
		}

		bool NearlyEqual(Vector3 left, Vector3 right)
		{
			return glm::length(left - right) <= 1.0e-5f;
		}

	} // namespace

	EditorViewport::EditorViewport()
	{
		m_Pivot = Vector3(0.0f);
		const Vector3 position(0.0f, 2.0f, 6.0f);
		const Vector3 offset = position - m_Pivot;
		m_Distance = std::max(glm::length(offset), 0.2f);
		m_Pitch = std::asin(std::clamp(offset.y / m_Distance, -1.0f, 1.0f));
		m_Yaw = std::atan2(offset.z, offset.x);
		m_Camera.SetPerspective(Pi * 0.5f, static_cast<float>(m_Width) / static_cast<float>(m_Height), 0.1f, 100.0f);
		UpdateCamera();
	}

	void EditorViewport::UpdateCamera()
	{
		m_Pitch = std::clamp(m_Pitch, -1.5f, 1.5f);
		m_Distance = std::clamp(m_Distance, 0.2f, 500.0f);
		const float cosPitch = std::cos(m_Pitch);
		const Vector3 offset(m_Distance * cosPitch * std::cos(m_Yaw), m_Distance * std::sin(m_Pitch),
							 m_Distance * cosPitch * std::sin(m_Yaw));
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

	void EditorViewport::SetTool(ViewportTool tool)
	{
		m_Tool = tool;
		if (m_Drag == ViewportDrag::Translate || m_Drag == ViewportDrag::Rotate || m_Drag == ViewportDrag::Scale)
			m_Drag = ViewportDrag::None;
	}

	void EditorViewport::Select(Entity entity)
	{
		m_Selection = entity;
	}

	void EditorViewport::ClearSelection()
	{
		m_Selection = {};
	}

	Bounds EditorViewport::WorldBounds(const Scene& scene, MeshLibrary& meshes, Entity entity) const
	{
		if (!scene.IsAlive(entity))
			return {};

		const TransformComponent* transform = scene.TryGetComponent<TransformComponent>(entity);
		if (transform == nullptr)
			return {};

		const MaterialComponent* material = scene.TryGetComponent<MaterialComponent>(entity);
		const PrimitiveComponent* primitive = scene.TryGetComponent<PrimitiveComponent>(entity);
		const MeshComponent* meshComponent = scene.TryGetComponent<MeshComponent>(entity);
		if (primitive != nullptr && (meshComponent == nullptr || meshComponent->AssetPath.empty()))
		{
			const Mesh* geometry = meshes.Shape(*primitive, material);
			if (geometry != nullptr)
				return geometry->ComputeBounds(transform->GetMatrix());
		}

		if (meshComponent != nullptr && !meshComponent->AssetPath.empty())
		{
			const std::filesystem::path resolved = Resolve(meshComponent->AssetPath);
			if (!resolved.empty())
			{
				std::string importError;
				const Mesh* geometry = material != nullptr ? meshes.LoadWithMaterial(resolved, *material, importError)
														   : meshes.Load(resolved, importError);
				if (geometry != nullptr)
					return geometry->ComputeBounds(transform->GetMatrix());
			}
		}

		return PlaceholderBounds(*transform);
	}

	void EditorViewport::FrameSelection(const Scene& scene, MeshLibrary& meshes)
	{
		if (!scene.IsAlive(m_Selection))
			return;

		const Bounds bounds = WorldBounds(scene, meshes, m_Selection);
		const Vector3 center = bounds.Valid ? (bounds.Min + bounds.Max) * 0.5f : scene.GetTranslation(m_Selection);
		const float radius = bounds.Valid ? glm::length(bounds.Max - bounds.Min) * 0.5f : 0.5f;
		m_Pivot = center;
		m_Distance = std::clamp(std::max(radius * 3.5f, 1.0f), 0.2f, 500.0f);
		UpdateCamera();
	}

	float EditorViewport::GizmoLength(const Scene& scene) const
	{
		const Vector3 position = scene.IsAlive(m_Selection) ? scene.GetTranslation(m_Selection) : m_Pivot;
		const float distance = glm::length(m_Camera.Position() - position);
		return std::max(0.25f, distance * 0.18f);
	}

	GizmoRay EditorViewport::PointerRay(float x, float y) const
	{
		GizmoRay ray;
		Vector3 origin;
		Vector3 direction(0.0f, 0.0f, -1.0f);
		if (!m_Camera.ScreenPointToRay(x, y, static_cast<float>(m_Width), static_cast<float>(m_Height), origin,
									   direction))
		{
			ray.Origin = m_Camera.Position();
			ray.Direction = SafeNormalize(m_Pivot - m_Camera.Position(), direction);
			return ray;
		}

		ray.Origin = origin;
		ray.Direction = direction;
		return ray;
	}

	std::filesystem::path EditorViewport::Resolve(const std::filesystem::path& path) const
	{
		std::error_code error;
		if (path.is_absolute())
			return std::filesystem::exists(path, error) ? path : std::filesystem::path{};

		if (!m_AssetRoot.empty())
		{
			const std::filesystem::path rooted = m_AssetRoot / path;
			if (std::filesystem::exists(rooted, error))
				return rooted;
		}

		if (std::filesystem::exists(path, error))
			return path;
		return {};
	}

	std::optional<Entity> EditorViewport::PickEntity(const Scene& scene, MeshLibrary& meshes, const GizmoRay& ray) const
	{
		const Vector3 direction = SafeNormalize(ray.Direction, Vector3(0.0f, 0.0f, -1.0f));
		std::optional<Entity> best;
		float bestDistance = std::numeric_limits<float>::max();
		for (const Entity entity : scene.GetEntities())
		{
			if (scene.IsPrefab(entity))
				continue;

			const TransformComponent* transform = scene.TryGetComponent<TransformComponent>(entity);
			if (transform == nullptr)
				continue;

			Bounds bounds;
			const MeshComponent* meshComponent = scene.TryGetComponent<MeshComponent>(entity);
			if (meshComponent != nullptr && !meshComponent->AssetPath.empty())
			{
				const std::filesystem::path resolved = Resolve(meshComponent->AssetPath);
				if (!resolved.empty())
				{
					std::string importError;
					const MaterialComponent* material = scene.TryGetComponent<MaterialComponent>(entity);
					const Mesh* geometry = material != nullptr
											   ? meshes.LoadWithMaterial(resolved, *material, importError)
											   : meshes.Load(resolved, importError);
					if (geometry != nullptr)
						bounds = geometry->ComputeBounds(transform->GetMatrix());
				}
			}

			if (!bounds.Valid)
				bounds = PlaceholderBounds(*transform);

			float distance = 0.0f;
			if (!RayBounds(ray.Origin, direction, bounds, distance) || distance >= bestDistance)
				continue;

			bestDistance = distance;
			best = entity;
		}

		return best;
	}

	std::optional<GizmoHit> EditorViewport::PickTranslate(const Scene& scene, const GizmoRay& ray) const
	{
		if (!scene.IsAlive(m_Selection))
			return std::nullopt;

		const float length = GizmoLength(scene);
		return MeshGizmo::PickTranslate(scene.GetTranslation(m_Selection), ray, length, PickRadius(length));
	}

	bool EditorViewport::Translate(Scene& scene, const GizmoRay& start, const GizmoRay& current, std::string& error)
	{
		if (!scene.IsAlive(m_Selection))
		{
			error = "No entity is selected";
			return false;
		}

		const std::optional<GizmoHit> hit = PickTranslate(scene, start);
		if (!hit.has_value())
		{
			error = "Translate gizmo was missed";
			return false;
		}

		const Vector3 position = scene.GetTranslation(m_Selection);
		scene.MoveWithChildren(m_Selection, MeshGizmo::Translate(position, hit->Axis, start, current));
		return true;
	}

	bool EditorViewport::BeginGizmoDrag(const Scene& scene, const GizmoRay& ray)
	{
		const float length = GizmoLength(scene);
		const float radius = PickRadius(length);
		const Vector3 position = scene.GetTranslation(m_Selection);
		std::optional<GizmoHit> hit;
		if (m_Tool == ViewportTool::Rotate)
			hit = MeshGizmo::PickRotate(position, ray, length, radius);
		else if (m_Tool == ViewportTool::Scale)
			hit = MeshGizmo::PickScale(position, ray, length, radius);
		else
			hit = MeshGizmo::PickTranslate(position, ray, length, radius);
		if (!hit.has_value())
			return false;

		m_Drag = m_Tool == ViewportTool::Rotate	 ? ViewportDrag::Rotate
				 : m_Tool == ViewportTool::Scale ? ViewportDrag::Scale
												 : ViewportDrag::Translate;
		m_GrabAxis = hit->Axis;
		m_GrabRay = ray;
		m_GrabTranslation = position;
		const TransformComponent* transform = scene.TryGetComponent<TransformComponent>(m_Selection);
		m_GrabRotation = transform != nullptr ? transform->Rotation : Quaternion(1.0f, 0.0f, 0.0f, 0.0f);
		m_GrabScale = scene.GetScale(m_Selection);
		return true;
	}

	bool EditorViewport::ApplyGizmoDrag(Scene& scene, const GizmoRay& ray)
	{
		if (m_Drag == ViewportDrag::Rotate)
		{
			const Quaternion rotation =
				MeshGizmo::Rotate(m_GrabRotation, m_GrabAxis, m_GrabTranslation, m_GrabRay, ray);
			scene.SetRotationEuler(m_Selection, glm::eulerAngles(rotation));
			const TransformComponent* transform = scene.TryGetComponent<TransformComponent>(m_Selection);
			const Quaternion written = transform != nullptr ? transform->Rotation : rotation;
			return std::abs(glm::dot(written, m_GrabRotation)) < 0.999999f;
		}

		if (m_Drag == ViewportDrag::Scale)
		{
			const Vector3 scale =
				MeshGizmo::Scale(m_GrabScale, m_GrabRotation, m_GrabAxis, m_GrabTranslation, m_GrabRay, ray);
			scene.SetScale(m_Selection, scale);
			return !NearlyEqual(scale, m_GrabScale);
		}

		const Vector3 moved = MeshGizmo::Translate(m_GrabTranslation, m_GrabAxis, m_GrabRay, ray);
		scene.MoveWithChildren(m_Selection, moved);
		return !NearlyEqual(moved, m_GrabTranslation);
	}

	bool EditorViewport::OrbitTo(float x, float y)
	{
		const float deltaX = x - m_LastPointerX;
		const float deltaY = y - m_LastPointerY;
		m_LastPointerX = x;
		m_LastPointerY = y;
		if (deltaX == 0.0f && deltaY == 0.0f)
			return false;

		m_Yaw -= deltaX * 0.01f;
		m_Pitch += deltaY * 0.01f;
		UpdateCamera();
		return true;
	}

	bool EditorViewport::PanTo(float x, float y)
	{
		const float deltaX = x - m_LastPointerX;
		const float deltaY = y - m_LastPointerY;
		m_LastPointerX = x;
		m_LastPointerY = y;
		if (deltaX == 0.0f && deltaY == 0.0f)
			return false;

		const Vector3 forward = SafeNormalize(m_Pivot - m_Camera.Position(), Vector3(0.0f, 0.0f, -1.0f));
		const Vector3 right = SafeNormalize(glm::cross(forward, Vector3(0.0f, 1.0f, 0.0f)), Vector3(1.0f, 0.0f, 0.0f));
		const Vector3 up = SafeNormalize(glm::cross(right, forward), Vector3(0.0f, 1.0f, 0.0f));
		const float scale = m_Distance * 0.002f;
		m_Pivot += right * (-deltaX * scale) + up * (deltaY * scale);
		UpdateCamera();
		return true;
	}

	ViewportAction EditorViewport::ApplyPointer(Scene& scene, MeshLibrary& meshes, const ViewportPointer& pointer,
												bool allowEdit)
	{
		ViewportAction action;
		if (m_Width == 0 || m_Height == 0)
			return action;

		if (std::isfinite(pointer.Scroll) && pointer.Scroll != 0.0f)
		{
			m_Distance *= std::exp(-pointer.Scroll * 0.15f);
			UpdateCamera();
			action.CameraMoved = true;
		}

		const bool transformDrag =
			m_Drag == ViewportDrag::Translate || m_Drag == ViewportDrag::Rotate || m_Drag == ViewportDrag::Scale;
		if (pointer.RightPressed && !transformDrag)
		{
			m_Drag = ViewportDrag::Orbit;
			m_LastPointerX = pointer.X;
			m_LastPointerY = pointer.Y;
		}
		if (pointer.MiddlePressed && !transformDrag)
		{
			m_Drag = ViewportDrag::Pan;
			m_LastPointerX = pointer.X;
			m_LastPointerY = pointer.Y;
		}
		if (pointer.LeftPressed)
		{
			const GizmoRay ray = PointerRay(pointer.X, pointer.Y);
			const bool grabbed = allowEdit && scene.IsAlive(m_Selection) && BeginGizmoDrag(scene, ray);
			if (!grabbed)
			{
				if (transformDrag)
					m_Drag = ViewportDrag::None;
				const std::optional<Entity> picked = PickEntity(scene, meshes, ray);
				if (picked.has_value())
				{
					if (*picked != m_Selection)
					{
						m_Selection = *picked;
						action.SelectionChanged = true;
					}
				}
				else if (m_Selection.IsValid())
				{
					m_Selection = {};
					action.SelectionChanged = true;
				}
			}
		}

		if (m_Drag == ViewportDrag::Orbit && pointer.RightDown)
			action.CameraMoved = OrbitTo(pointer.X, pointer.Y) || action.CameraMoved;
		else if (m_Drag == ViewportDrag::Pan && pointer.MiddleDown)
			action.CameraMoved = PanTo(pointer.X, pointer.Y) || action.CameraMoved;
		else if (allowEdit && pointer.LeftDown && scene.IsAlive(m_Selection) &&
				 (m_Drag == ViewportDrag::Translate || m_Drag == ViewportDrag::Rotate || m_Drag == ViewportDrag::Scale))
			action.TransformChanged = ApplyGizmoDrag(scene, PointerRay(pointer.X, pointer.Y));

		if (!pointer.LeftDown &&
			(m_Drag == ViewportDrag::Translate || m_Drag == ViewportDrag::Rotate || m_Drag == ViewportDrag::Scale))
			m_Drag = ViewportDrag::None;
		if (!pointer.RightDown && m_Drag == ViewportDrag::Orbit)
			m_Drag = ViewportDrag::None;
		if (!pointer.MiddleDown && m_Drag == ViewportDrag::Pan)
			m_Drag = ViewportDrag::None;

		return action;
	}

	RenderWorld EditorViewport::BuildRenderWorld(const Scene& scene, MeshLibrary& meshes, std::string& error) const
	{
		error.clear();
		RenderWorld world;
		world.SceneCamera = m_Camera;
		world.Width = m_Width;
		world.Height = m_Height;
		world.Sun.Direction = Vector3(-0.3f, -1.0f, -0.2f);

		for (const Entity entity : scene.GetEntities())
		{
			if (scene.IsPrefab(entity))
				continue;

			const MaterialComponent* material = scene.TryGetComponent<MaterialComponent>(entity);
			const PrimitiveComponent* primitive = scene.TryGetComponent<PrimitiveComponent>(entity);
			const MeshComponent* meshComponent = scene.TryGetComponent<MeshComponent>(entity);
			if ((meshComponent == nullptr || meshComponent->AssetPath.empty()) && primitive == nullptr)
				continue;
			if (primitive != nullptr && (meshComponent == nullptr || meshComponent->AssetPath.empty()))
			{
				const TransformComponent* transform = scene.TryGetComponent<TransformComponent>(entity);
				if (transform == nullptr)
					continue;

				RenderInstance instance;
				instance.Geometry = meshes.Shape(*primitive, material);
				instance.Transform = transform->GetMatrix();
				world.Instances.push_back(instance);
				continue;
			}

			const TransformComponent* transform = scene.TryGetComponent<TransformComponent>(entity);
			if (transform == nullptr)
				continue;

			const std::filesystem::path resolved = Resolve(meshComponent->AssetPath);
			if (resolved.empty())
			{
				error = "Mesh file is missing";
				continue;
			}

			std::string importError;
			const Mesh* geometry = material != nullptr ? meshes.LoadWithMaterial(resolved, *material, importError)
													   : meshes.Load(resolved, importError);
			if (geometry == nullptr)
			{
				error = importError.empty() ? "Mesh import failed" : importError;
				continue;
			}

			RenderInstance instance;
			instance.Geometry = geometry;
			instance.Transform = transform->GetMatrix();
			world.Instances.push_back(instance);
		}

		return world;
	}

} // namespace Tension::Editor
