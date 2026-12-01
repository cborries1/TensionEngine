#include "Tension/Scene/SceneView.h"

#include "Tension/Math/Math.h"

#include <cmath>
#include <unordered_set>

namespace Tension
{

	namespace
	{

		constexpr Vector3 DefaultSunDirection{-0.4f, -1.0f, -0.3f};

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

		bool Finite(Vector3 value)
		{
			return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
		}

		void AppendError(std::string& error, const std::string& message)
		{
			if (message.empty() || error.find(message) != std::string::npos)
				return;
			if (!error.empty())
				error += '\n';
			error += message;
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

	Camera DefaultSceneCamera(float aspect)
	{
		if (!(aspect > 0.0f) || !std::isfinite(aspect))
			aspect = 1.0f;

		Camera camera;
		camera.SetPerspective(Pi / 3.0f, aspect, 0.1f, 500.0f);
		camera.LookAt(Vector3(0.0f, 3.0f, 8.0f), Vector3(0.0f, 0.5f, 0.0f), Vector3(0.0f, 1.0f, 0.0f));
		return camera;
	}

	RenderView ToRenderView(const Camera& camera)
	{
		RenderView view;
		view.View = camera.View();
		view.Projection = camera.Projection();
		view.Position = camera.Position();
		view.FovY = camera.FovY();
		view.NearPlane = camera.NearPlane();
		view.FarPlane = camera.FarPlane();
		return view;
	}

	RenderSun SceneSun(const Scene& scene, bool& hasSun)
	{
		RenderSun sun;
		sun.Direction = DefaultSunDirection;
		hasSun = false;
		for (const Entity entity : scene.GetEntities())
		{
			if (scene.IsPrefab(entity))
				continue;
			const DirectionalLightComponent* component = scene.TryGetComponent<DirectionalLightComponent>(entity);
			if (component == nullptr || !Finite(component->Color) || !std::isfinite(component->Intensity))
				continue;

			sun.Direction = Forward(scene.TryGetComponent<TransformComponent>(entity));
			sun.Color = component->Color;
			sun.Intensity = std::max(component->Intensity, 0.0f);
			sun.CastShadows = component->CastShadows;
			hasSun = true;
			return sun;
		}
		return sun;
	}

	std::filesystem::path ResolveSceneAsset(const std::filesystem::path& path, const std::filesystem::path& assetRoot)
	{
		std::error_code error;
		if (path.empty())
			return {};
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

	RenderScene BuildRenderScene(const Scene& scene, SceneAssets& assets, const Camera& camera, Entity selection,
								 std::string& error)
	{
		error.clear();
		RenderScene render;
		render.Camera = ToRenderView(camera);
		render.Sun = SceneSun(scene, render.HasSun);
		render.Time = static_cast<float>(scene.GetTime());

		const SceneSettings& settings = scene.GetSettings();
		render.Environment.Intensity = std::max(settings.EnvironmentIntensity, 0.0f);
		render.Environment.Rotation = settings.EnvironmentRotation;
		render.Environment.ShowSky = settings.ShowSky;
		render.Environment.BackgroundColor = settings.BackgroundColor;
		if (!settings.Environment.empty() && assets.Environments != nullptr)
		{
			const std::filesystem::path path = ResolveSceneAsset(settings.Environment, assets.AssetRoot);
			if (path.empty())
				AppendError(error, "Environment is missing: " + settings.Environment);
			else
			{
				std::string loadError;
				render.Environment.Hdri = assets.Environments->Load(path, loadError);
				AppendError(error, loadError);
			}
		}

		render.Sun.CastShadows = render.Sun.CastShadows && settings.Shadows;
		render.Shadows.MaxDistance = std::max(settings.ShadowDistance, 1.0f);
		render.Shadows.Softness = std::max(settings.ShadowSoftness, 0.0f);

		render.Post.Exposure = std::max(settings.Exposure, 0.0f);
		render.Post.Tonemap = static_cast<Tonemapper>(settings.Tonemap);
		render.Post.Bloom = settings.Bloom;
		render.Post.BloomStrength = std::clamp(settings.BloomStrength, 0.0f, 1.0f);
		render.Post.AmbientOcclusion = settings.AmbientOcclusion;
		render.Post.AmbientOcclusionRadius = std::max(settings.AmbientOcclusionRadius, 0.01f);
		render.Post.AmbientOcclusionIntensity = std::max(settings.AmbientOcclusionIntensity, 0.0f);
		render.Post.AntiAliasing = settings.AntiAliasing;
		render.Post.Vignette = std::max(settings.Vignette, 0.0f);

		std::unordered_set<std::uint64_t> selected;
		if (selection.IsValid() && scene.IsAlive(selection))
		{
			std::vector<Entity> pending{selection};
			while (!pending.empty())
			{
				const Entity entity = pending.back();
				pending.pop_back();
				selected.insert(PackEntity(entity));
				for (const Entity child : scene.GetChildren(entity))
					pending.push_back(child);
			}
		}

		for (const Entity entity : scene.GetEntities())
		{
			if (scene.IsPrefab(entity))
				continue;

			const TransformComponent* transform = scene.TryGetComponent<TransformComponent>(entity);
			if (transform == nullptr)
				continue;

			if (const PointLightComponent* light = scene.TryGetComponent<PointLightComponent>(entity))
			{
				RenderLight point;
				point.Type = RenderLightType::Point;
				point.Position = transform->Translation;
				point.Color = light->Color;
				point.Intensity = std::max(light->Intensity, 0.0f);
				point.Range = std::max(light->Range, 0.01f);
				render.Lights.push_back(point);
			}
			if (const SpotLightComponent* light = scene.TryGetComponent<SpotLightComponent>(entity))
			{
				RenderLight spot;
				spot.Type = RenderLightType::Spot;
				spot.Position = transform->Translation;
				spot.Direction = Forward(transform);
				spot.Color = light->Color;
				spot.Intensity = std::max(light->Intensity, 0.0f);
				spot.Range = std::max(light->Range, 0.01f);
				spot.OuterAngle = std::clamp(light->OuterAngle, 0.01f, Pi * 0.5f);
				spot.InnerAngle = std::clamp(light->InnerAngle, 0.0f, spot.OuterAngle);
				render.Lights.push_back(spot);
			}

			const Mesh* mesh = nullptr;
			if (const PrimitiveComponent* primitive = scene.TryGetComponent<PrimitiveComponent>(entity))
			{
				if (assets.Meshes != nullptr)
					mesh = assets.Meshes->Shape(*primitive);
			}
			else if (const MeshComponent* component = scene.TryGetComponent<MeshComponent>(entity))
			{
				if (!component->AssetPath.empty() && assets.Meshes != nullptr)
				{
					const std::filesystem::path path = ResolveSceneAsset(component->AssetPath, assets.AssetRoot);
					if (path.empty())
						AppendError(error, "Mesh is missing: " + component->AssetPath);
					else
					{
						std::string loadError;
						mesh = assets.Meshes->Load(path, loadError);
						AppendError(error, loadError);
					}
				}
			}
			if (mesh == nullptr)
				continue;

			RenderItem item;
			item.Geometry = mesh;
			item.Transform = transform->GetMatrix();
			item.Selected = selected.contains(PackEntity(entity));
			if (const MaterialComponent* material = scene.TryGetComponent<MaterialComponent>(entity))
			{
				item.HasOverride = true;
				item.Override.BaseColor = material->BaseColorFactor;
				item.Override.Metallic = std::clamp(material->MetallicFactor, 0.0f, 1.0f);
				item.Override.Roughness = std::clamp(material->RoughnessFactor, 0.0f, 1.0f);
				item.Override.Emissive = glm::max(material->EmissiveFactor, Vector3(0.0f));
				item.Override.UvScale = material->UvScale;
				item.Override.Unlit = material->Unlit;
				if (!material->BaseColorTexture.empty() && assets.Textures != nullptr)
				{
					const std::filesystem::path path = ResolveSceneAsset(material->BaseColorTexture, assets.AssetRoot);
					if (path.empty())
						AppendError(error, "Texture is missing: " + material->BaseColorTexture);
					else
					{
						std::string loadError;
						item.Override.BaseColorTexture = assets.Textures->Load(path, loadError);
						AppendError(error, loadError);
					}
				}
			}
			render.Items.push_back(item);
		}

		return render;
	}

} // namespace Tension
