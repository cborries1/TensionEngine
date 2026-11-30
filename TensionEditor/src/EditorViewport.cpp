#include "EditorViewport.h"

#include "Tension/Math/Math.h"

namespace Tension::Editor
{

	EditorViewport::EditorViewport()
	{
		m_Camera.SetPerspective(Pi * 0.5f, static_cast<float>(m_Width) / static_cast<float>(m_Height), 0.1f, 100.0f);
		m_Camera.LookAt(Vector3(0.0f, 2.0f, 6.0f), Vector3(0.0f), Vector3(0.0f, 1.0f, 0.0f));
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

	void EditorViewport::Select(Entity entity)
	{
		m_Selection = entity;
	}

	void EditorViewport::ClearSelection()
	{
		m_Selection = {};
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

	std::optional<GizmoHit> EditorViewport::PickTranslate(const Scene& scene, const GizmoRay& ray) const
	{
		if (!scene.IsAlive(m_Selection))
			return std::nullopt;

		return MeshGizmo::PickTranslate(scene.GetTranslation(m_Selection), ray, MeshGizmo::DefaultAxisLength,
										MeshGizmo::DefaultPickRadius);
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
		scene.SetTranslation(m_Selection, MeshGizmo::Translate(position, hit->Axis, start, current));
		return true;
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

			const MeshComponent* meshComponent = scene.TryGetComponent<MeshComponent>(entity);
			if (meshComponent == nullptr || meshComponent->AssetPath.empty())
				continue;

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
			const MaterialComponent* material = scene.TryGetComponent<MaterialComponent>(entity);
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
