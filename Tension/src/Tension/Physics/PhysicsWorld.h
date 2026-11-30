#pragma once

#include "Tension/Scene/Components.h"

#include <cstdint>
#include <memory>
#include <optional>

namespace Tension
{

	// Handle to a body inside one PhysicsWorld. A destroyed body does not match a recycled index.
	class PhysicsBody
	{
	public:
		PhysicsBody() = default;

		bool IsValid() const
		{
			return m_Index != 0;
		}

		explicit operator bool() const
		{
			return IsValid();
		}

		bool operator==(PhysicsBody other) const
		{
			return m_Index == other.m_Index && m_Generation == other.m_Generation;
		}

		bool operator!=(PhysicsBody other) const
		{
			return !(*this == other);
		}

		std::uint64_t GetKey() const
		{
			return (static_cast<std::uint64_t>(m_Generation) << 32) | m_Index;
		}

	private:
		friend class PhysicsWorld;

		std::uint32_t m_Index = 0;
		std::uint32_t m_Generation = 0;
	};

	struct PhysicsRaycastHit
	{
		PhysicsBody Body;
		Vector3 Point{0.0f};
		Vector3 Normal{0.0f, 1.0f, 0.0f};
		float Distance = 0.0f;
	};

	// Rigid-body world. Box, sphere, and capsule colliders are supported.
	// AddImpulse applies a linear impulse at the center of mass: velocity changes by impulse / mass.
	class PhysicsWorld
	{
	public:
		static constexpr float StepSeconds = 1.0f / 60.0f;

		PhysicsWorld();
		~PhysicsWorld();

		PhysicsWorld(const PhysicsWorld&) = delete;
		PhysicsWorld& operator=(const PhysicsWorld&) = delete;
		PhysicsWorld(PhysicsWorld&&) = delete;
		PhysicsWorld& operator=(PhysicsWorld&&) = delete;

		void SetGravity(Vector3 gravity);
		Vector3 GetGravity() const;

		PhysicsBody CreateBody(const TransformComponent& transform, const RigidBodyComponent& body);
		void DestroyBody(PhysicsBody body);
		bool IsAlive(PhysicsBody body) const;

		void ApplyBody(PhysicsBody body, const RigidBodyComponent& description);
		void SetColliders(PhysicsBody body, const BoxColliderComponent* box, const SphereColliderComponent* sphere,
						  const CapsuleColliderComponent* capsule, Vector3 scale);
		void SetMass(PhysicsBody body, float mass);

		void SetTransform(PhysicsBody body, const TransformComponent& transform);
		TransformComponent GetTransform(PhysicsBody body) const;

		void SetLinearVelocity(PhysicsBody body, Vector3 velocity);
		Vector3 GetLinearVelocity(PhysicsBody body) const;
		void SetAngularVelocity(PhysicsBody body, Vector3 velocity);
		Vector3 GetAngularVelocity(PhysicsBody body) const;

		void AddForce(PhysicsBody body, Vector3 force);
		void AddImpulse(PhysicsBody body, Vector3 impulse);

		void Step(float seconds);

		bool AreOverlapping(PhysicsBody first, PhysicsBody second);
		bool IsTriggerOverlapping(PhysicsBody first, PhysicsBody second) const;

		std::optional<PhysicsRaycastHit> Raycast(Vector3 origin, Vector3 direction, float maxDistance) const;

	private:
		struct World;
		std::unique_ptr<World> m_World;
	};

} // namespace Tension
