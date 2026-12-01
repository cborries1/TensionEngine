#pragma once

#include "Tension/Math/Math.h"

#include <string>
#include <string_view>

namespace Tension
{

	// Rotation is a quaternion so a physics step does not drift through Euler angles.
	// Euler accessors are radians, matching the rest of the engine.
	struct TransformComponent
	{
		static constexpr std::string_view TypeName = "Transform";

		Vector3 Translation{0.0f};
		Quaternion Rotation = Quaternion(1.0f, 0.0f, 0.0f, 0.0f);
		Vector3 Scale{1.0f};

		void SetEulerRadians(Vector3 eulerRadians)
		{
			Rotation = Quaternion(eulerRadians);
		}

		Vector3 GetEulerRadians() const
		{
			return glm::eulerAngles(Rotation);
		}

		Mat4 GetMatrix() const
		{
			return glm::translate(Mat4(1.0f), Translation) * glm::mat4_cast(Rotation) * glm::scale(Mat4(1.0f), Scale);
		}
	};

	enum class BodyType : std::uint8_t
	{
		Static = 0,
		Kinematic,
		Dynamic
	};

	// Authoring state for a rigid body. The scene keeps the simulated body in step with these fields.
	struct RigidBodyComponent
	{
		static constexpr std::string_view TypeName = "RigidBody";

		BodyType Type = BodyType::Dynamic;
		float Mass = 1.0f;
		float LinearDamping = 0.0f;
		float AngularDamping = 0.0f;
		bool GravityEnabled = true;
		bool RotationLocked = false;
		Vector3 LinearVelocity{0.0f};
		Vector3 AngularVelocity{0.0f};
	};

	struct ColliderMaterial
	{
		float Friction = 0.5f;
		float Restitution = 0.0f;
		bool IsTrigger = false;
	};

	// Half extents are in the entity's local space, before scale.
	struct BoxColliderComponent : ColliderMaterial
	{
		static constexpr std::string_view TypeName = "BoxCollider";

		Vector3 HalfExtents{0.5f};
		Vector3 Offset{0.0f};
	};

	struct SphereColliderComponent : ColliderMaterial
	{
		static constexpr std::string_view TypeName = "SphereCollider";

		float Radius = 0.5f;
		Vector3 Offset{0.0f};
	};

	// Height is the distance between the centers of the capsule's end spheres, along local Y, before scale.
	struct CapsuleColliderComponent : ColliderMaterial
	{
		static constexpr std::string_view TypeName = "CapsuleCollider";

		float Radius = 0.5f;
		float Height = 1.0f;
		Vector3 Offset{0.0f};
	};

	// Source is Lua. OnCreate, OnUpdate, and OnDestroy are optional functions in that chunk.
	// OnUpdate receives the frame timestep in seconds. The global entity is the owner.
	struct ScriptComponent
	{
		static constexpr std::string_view TypeName = "Script";

		std::string Name;
		std::string Source;
	};

	enum class PrimitiveShape : std::uint8_t
	{
		Cube = 0,
		Sphere,
		Plane
	};

	// A generated mesh. Size is the full width, height, and depth of a cube or plane.
	// A sphere uses Size.x as its diameter. The shape is centered on the entity origin.
	struct PrimitiveComponent
	{
		static constexpr std::string_view TypeName = "Primitive";

		PrimitiveShape Shape = PrimitiveShape::Cube;
		Vector3 Size{1.0f, 1.0f, 1.0f};
	};

	// Path of a glTF or GLB asset. Relative paths are resolved from the scene file's directory.
	// An empty path means the entity has no mesh.
	struct MeshComponent
	{
		static constexpr std::string_view TypeName = "Mesh";

		std::string AssetPath;
	};

	// A decoded sound played when the scene starts. Volume is a linear gain from 0 to 1.
	// Relative paths are resolved from the scene file's directory.
	struct SoundComponent
	{
		static constexpr std::string_view TypeName = "Sound";

		std::string AssetPath;
		float Volume = 1.0f;
		bool Loop = false;
		bool PlayOnStart = true;
	};

	// Perspective view. FieldOfView is the vertical angle in radians.
	// The entity faces along local -Z, and local +Y is up.
	// The primary camera is the play view. When none is primary, the first camera is used.
	struct CameraComponent
	{
		static constexpr std::string_view TypeName = "Camera";

		float FieldOfView = Pi / 3.0f;
		float NearPlane = 0.1f;
		float FarPlane = 500.0f;
		bool Primary = true;
	};

	// The sun: a directional light aimed along the entity's local -Z.
	// Color is linear RGB. Intensity scales that color; 3 is bright daylight.
	// The first directional light in the scene is the sun. Only one is used.
	struct DirectionalLightComponent
	{
		static constexpr std::string_view TypeName = "DirectionalLight";

		Vector3 Color{1.0f, 0.96f, 0.9f};
		float Intensity = 3.0f;
		bool CastShadows = true;
	};

	// Light from the entity's position in every direction. Range is the distance where it fades to zero.
	struct PointLightComponent
	{
		static constexpr std::string_view TypeName = "PointLight";

		Vector3 Color{1.0f, 1.0f, 1.0f};
		float Intensity = 10.0f;
		float Range = 10.0f;
	};

	// A cone of light from the entity's position along its local -Z. Angles are half-angles in radians.
	struct SpotLightComponent
	{
		static constexpr std::string_view TypeName = "SpotLight";

		Vector3 Color{1.0f, 1.0f, 1.0f};
		float Intensity = 20.0f;
		float Range = 15.0f;
		float InnerAngle = 0.35f;
		float OuterAngle = 0.55f;
	};

	// Surface values authored on an entity. At draw time they replace the factors on every material of
	// the entity's mesh. BaseColorTexture, when set, is a PNG or JPEG path that replaces the base color
	// texture. Normal maps, alpha cutoff, and the other textures stay on the imported mesh.
	// A BaseColorFactor alpha below 1 draws the surface as transparent.
	struct MaterialComponent
	{
		static constexpr std::string_view TypeName = "Material";

		std::string Name;
		Vector4 BaseColorFactor{1.0f, 1.0f, 1.0f, 1.0f};
		float MetallicFactor = 0.0f;
		float RoughnessFactor = 0.5f;
		// Linear RGB. Values above 1 glow and bloom.
		Vector3 EmissiveFactor{0.0f, 0.0f, 0.0f};
		std::string BaseColorTexture;
		float UvScale = 1.0f;
		// Ignores lighting and draws BaseColor plus emissive.
		bool Unlit = false;
	};

} // namespace Tension
