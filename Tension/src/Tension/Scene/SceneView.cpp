#include "Tension/Scene/SceneView.h"

#include "Tension/Math/Math.h"

#include <cmath>
#include <filesystem>

namespace Tension
{

	namespace
	{

		constexpr Vector3 DefaultSunDirection{-0.3f, -1.0f, -0.2f};

		bool CameraSettingsValid(const CameraComponent& camera)
		{
			return camera.FieldOfView > 0.0f && camera.FieldOfView < Pi && camera.NearPlane > 0.0f &&
				   camera.FarPlane > camera.NearPlane && std::isfinite(camera.FieldOfView) &&
				   std::isfinite(camera.NearPlane) && std::isfinite(camera.FarPlane);
		}

		Vector3 Forward(const TransformComponent* transform)
		{
			const Quaternion rotation = transform != nullptr ? transform->Rotation : Quaternion(1.0f, 0.0f, 0.0f, 0.0f);
			return SafeNormalize(rotation * Vector3(0.0f, 0.0f, -1.0f), Vector3(0.0f, 0.0f, -1.0f));
		}

		Vector3 Up(const TransformComponent* transform, Vector3 forward)
		{
			const Quaternion rotation = transform != nullptr ? transform->Rotation : Quaternion(1.0f, 0.0f, 0.0f, 0.0f);
			Vector3 up = rotation * Vector3(0.0f, 1.0f, 0.0f);
			if (glm::length(up) <= 1.0e-6f || std::abs(glm::dot(SafeNormalize(up, forward), forward)) > 0.99f)
				up = std::abs(forward.y) > 0.9f ? Vector3(0.0f, 0.0f, 1.0f) : Vector3(0.0f, 1.0f, 0.0f);
			return up;
		}

	} // namespace

	bool MakePlayCamera(const Scene& scene, float aspect, Camera& camera)
	{
		if (!(aspect > 0.0f) || !std::isfinite(aspect))
			return false;

		Entity chosen{};
		bool chosenPrimary = false;
		for (const Entity entity : scene.GetEntities())
		{
			if (scene.IsPrefab(entity))
				continue;
			const CameraComponent* component = scene.TryGetComponent<CameraComponent>(entity);
			if (component == nullptr || !CameraSettingsValid(*component))
				continue;
			if (!chosen.IsValid() || (component->Primary && !chosenPrimary))
			{
				chosen = entity;
				chosenPrimary = component->Primary;
			}
		}

		const CameraComponent* component = scene.TryGetComponent<CameraComponent>(chosen);
		if (component == nullptr)
			return false;

		const TransformComponent* transform = scene.TryGetComponent<TransformComponent>(chosen);
		const Vector3 position = transform != nullptr ? transform->Translation : Vector3(0.0f);
		const Vector3 forward = Forward(transform);
		camera.SetPerspective(component->FieldOfView, aspect, component->NearPlane, component->FarPlane);
		camera.LookAt(position, position + forward, Up(transform, forward));
		return camera.IsValid();
	}

	DirectionalLight SceneDirectionalLight(const Scene& scene)
	{
		DirectionalLight light;
		light.Direction = DefaultSunDirection;
		for (const Entity entity : scene.GetEntities())
		{
			if (scene.IsPrefab(entity))
				continue;
			const DirectionalLightComponent* component = scene.TryGetComponent<DirectionalLightComponent>(entity);
			if (component == nullptr)
				continue;
			if (!std::isfinite(component->Color.x) || !std::isfinite(component->Color.y) ||
				!std::isfinite(component->Color.z) || !std::isfinite(component->Intensity))
				continue;

			const TransformComponent* transform = scene.TryGetComponent<TransformComponent>(entity);
			light.Direction = Forward(transform);
			light.Color = component->Color;
			light.Intensity = component->Intensity;
			return light;
		}
		return light;
	}

	Camera DefaultSceneCamera(float aspect)
	{
		if (!(aspect > 0.0f) || !std::isfinite(aspect))
			aspect = 1.0f;

		Camera camera;
		camera.SetPerspective(Pi * 0.5f, aspect, 0.1f, 100.0f);
		camera.LookAt(Vector3(0.0f, 2.0f, 6.0f), Vector3(0.0f), Vector3(0.0f, 1.0f, 0.0f));
		return camera;
	}

	namespace
	{

		std::filesystem::path ResolveAsset(const std::filesystem::path& path, const std::filesystem::path& assetRoot)
		{
			std::error_code error;
			if (path.is_absolute())
				return std::filesystem::exists(path, error) ? path : std::filesystem::path{};

			if (!assetRoot.empty())
			{
				const std::filesystem::path rooted = assetRoot / path;
				if (std::filesystem::exists(rooted, error))
					return rooted;
			}

			if (std::filesystem::exists(path, error))
				return path;
			return {};
		}

	} // namespace

	RenderWorld BuildSceneFrame(const Scene& scene, MeshLibrary& meshes, EnvironmentLibrary& environments,
								const Camera& camera, std::uint32_t width, std::uint32_t height,
								const std::filesystem::path& assetRoot, std::string& error)
	{
		error.clear();
		RenderWorld world;
		world.SceneCamera = camera;
		world.Sun = SceneDirectionalLight(scene);
		world.Shadows = ShadowSettings{};
		world.AmbientOcclusion = SsaoSettings{};
		world.Hdr = HdrPipeline{};
		world.Hdr.Exposure = scene.GetLighting().Exposure;
		world.Width = width;
		world.Height = height;

		if (!scene.GetLighting().Environment.empty())
		{
			const std::filesystem::path environment = ResolveAsset(scene.GetLighting().Environment, assetRoot);
			if (environment.empty())
				error = "Environment file is missing";
			else
			{
				std::string environmentError;
				world.Environment = environments.Load(environment, environmentError);
				if (world.Environment == nullptr && error.empty())
					error = environmentError.empty() ? "Environment bake failed" : environmentError;
			}
		}

		for (const Entity entity : scene.GetEntities())
		{
			if (scene.IsPrefab(entity))
				continue;

			const MaterialComponent* material = scene.TryGetComponent<MaterialComponent>(entity);
			const PrimitiveComponent* primitive = scene.TryGetComponent<PrimitiveComponent>(entity);
			const MeshComponent* meshComponent = scene.TryGetComponent<MeshComponent>(entity);
			if ((meshComponent == nullptr || meshComponent->AssetPath.empty()) && primitive == nullptr)
				continue;

			const TransformComponent* transform = scene.TryGetComponent<TransformComponent>(entity);
			if (transform == nullptr)
				continue;

			if (primitive != nullptr && (meshComponent == nullptr || meshComponent->AssetPath.empty()))
			{
				RenderInstance instance;
				instance.Geometry = meshes.Shape(*primitive, material);
				instance.Transform = transform->GetMatrix();
				world.Instances.push_back(instance);
				continue;
			}

			const std::filesystem::path resolved = ResolveAsset(meshComponent->AssetPath, assetRoot);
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

} // namespace Tension
