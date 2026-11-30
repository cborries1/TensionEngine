#include "Tension/Scene/SceneView.h"

#include "Tension/Math/Math.h"

#include <cmath>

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

} // namespace Tension
