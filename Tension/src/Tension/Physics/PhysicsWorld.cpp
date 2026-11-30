#include "Tension/Physics/PhysicsWorld.h"

#include "Tension/Math/Math.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wnested-anon-types"
#pragma clang diagnostic ignored "-Wpedantic"
#endif
#include <reactphysics3d/reactphysics3d.h>
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

namespace Tension
{

	namespace
	{

		constexpr float MinimumExtent = 0.001f;
		constexpr float MinimumDynamicMass = 0.0001f;

		struct OwnedShape
		{
			enum class Kind
			{
				Box,
				Sphere,
				Capsule
			};

			Kind ShapeKind = Kind::Box;
			rp3d::CollisionShape* Shape = nullptr;
		};

		struct Record
		{
			std::uint32_t Generation = 1;
			bool Alive = false;
			PhysicsBody Handle;
			rp3d::RigidBody* Native = nullptr;
			float Mass = 1.0f;
			BodyType Type = BodyType::Dynamic;
			std::vector<OwnedShape> Shapes;
		};

		struct BodyPair
		{
			std::uint64_t First = 0;
			std::uint64_t Second = 0;

			bool operator==(BodyPair other) const
			{
				return First == other.First && Second == other.Second;
			}
		};

		struct BodyPairHash
		{
			std::size_t operator()(BodyPair pair) const
			{
				const std::uint64_t mixed =
					pair.First ^ (pair.Second + 0x9e3779b97f4a7c15ull + (pair.First << 6) + (pair.First >> 2));
				return static_cast<std::size_t>(mixed);
			}
		};

		rp3d::Vector3 ToVector(Vector3 value)
		{
			return rp3d::Vector3(value.x, value.y, value.z);
		}

		Vector3 FromVector(const rp3d::Vector3& value)
		{
			return Vector3(value.x, value.y, value.z);
		}

		rp3d::Quaternion ToQuaternion(Quaternion rotation)
		{
			return rp3d::Quaternion(rotation.x, rotation.y, rotation.z, rotation.w);
		}

		Quaternion FromQuaternion(const rp3d::Quaternion& rotation)
		{
			return Quaternion(rotation.w, rotation.x, rotation.y, rotation.z);
		}

		rp3d::Transform ToTransform(const TransformComponent& transform)
		{
			return rp3d::Transform(ToVector(transform.Translation), ToQuaternion(transform.Rotation));
		}

		rp3d::BodyType ToNativeType(BodyType type)
		{
			switch (type)
			{
				case BodyType::Static:
					return rp3d::BodyType::STATIC;
				case BodyType::Kinematic:
					return rp3d::BodyType::KINEMATIC;
				case BodyType::Dynamic:
					return rp3d::BodyType::DYNAMIC;
			}

			return rp3d::BodyType::DYNAMIC;
		}

		float ScaledExtent(float size, float scale)
		{
			return std::max(std::fabs(size * scale), MinimumExtent);
		}

		rp3d::Vector3 ScaledOffset(Vector3 offset, Vector3 scale)
		{
			return rp3d::Vector3(offset.x * scale.x, offset.y * scale.y, offset.z * scale.z);
		}

		void Wake(rp3d::RigidBody* body)
		{
			if (body != nullptr)
				body->setIsSleeping(false);
		}

		BodyPair OrderedPair(PhysicsBody first, PhysicsBody second)
		{
			BodyPair pair;
			pair.First = first.GetKey();
			pair.Second = second.GetKey();
			if (pair.First > pair.Second)
				std::swap(pair.First, pair.Second);
			return pair;
		}

		float NativeMass(const Record& record)
		{
			const float mass = std::max(record.Mass, 0.0f);
			if (record.Type == BodyType::Dynamic)
				return std::max(mass, MinimumDynamicMass);
			return mass;
		}

	} // namespace

	struct PhysicsWorld::World
	{
		struct TriggerListener : rp3d::EventListener
		{
			World* Owner = nullptr;

			void onContact(const rp3d::CollisionCallback::CallbackData& callbackData) override;
			void onTrigger(const rp3d::OverlapCallback::CallbackData& callbackData) override;
		};

		World()
		{
			Records.emplace_back();

			rp3d::PhysicsWorld::WorldSettings settings;
			settings.worldName = "Tension";
			settings.gravity = rp3d::Vector3(0.0f, -9.81f, 0.0f);
			settings.defaultBounciness = 0.0f;
			settings.defaultFrictionCoefficient = 0.5f;
			settings.defaultVelocitySolverNbIterations = 15;
			settings.defaultPositionSolverNbIterations = 8;
			settings.isSleepingEnabled = true;

			Events.Owner = this;
			Native = Common.createPhysicsWorld(settings);
			if (Native != nullptr)
				Native->setEventListener(&Events);
		}

		~World()
		{
			if (Native != nullptr)
				Native->setEventListener(nullptr);

			for (Record& record : Records)
			{
				if (record.Native != nullptr && Native != nullptr)
				{
					while (record.Native->getNbColliders() > 0)
					{
						const auto last = record.Native->getNbColliders() - 1;
						record.Native->removeCollider(record.Native->getCollider(last));
					}
					Native->destroyRigidBody(record.Native);
					record.Native = nullptr;
				}

				for (OwnedShape& owned : record.Shapes)
					DestroyShape(owned);
				record.Shapes.clear();
			}

			if (Native != nullptr)
			{
				Common.destroyPhysicsWorld(Native);
				Native = nullptr;
			}
		}

		void DestroyShape(OwnedShape& owned)
		{
			if (owned.Shape == nullptr)
				return;

			switch (owned.ShapeKind)
			{
				case OwnedShape::Kind::Box:
					Common.destroyBoxShape(static_cast<rp3d::BoxShape*>(owned.Shape));
					break;
				case OwnedShape::Kind::Sphere:
					Common.destroySphereShape(static_cast<rp3d::SphereShape*>(owned.Shape));
					break;
				case OwnedShape::Kind::Capsule:
					Common.destroyCapsuleShape(static_cast<rp3d::CapsuleShape*>(owned.Shape));
					break;
			}

			owned.Shape = nullptr;
		}

		void ErasePairs(std::unordered_set<BodyPair, BodyPairHash>& pairs, std::uint64_t key)
		{
			for (auto pair = pairs.begin(); pair != pairs.end();)
			{
				if (pair->First == key || pair->Second == key)
					pair = pairs.erase(pair);
				else
					++pair;
			}
		}

		TriggerListener Events;
		rp3d::PhysicsCommon Common;
		rp3d::PhysicsWorld* Native = nullptr;
		std::vector<Record> Records;
		std::vector<std::uint32_t> FreeIndices;
		std::unordered_map<const rp3d::Body*, PhysicsBody> Handles;
		std::unordered_set<BodyPair, BodyPairHash> TriggerPairs;
		std::unordered_set<BodyPair, BodyPairHash> ContactPairs;

		Record* Find(PhysicsBody body);
		const Record* Find(PhysicsBody body) const;
		void ClearColliderShapes(Record& record);
	};

	void PhysicsWorld::World::TriggerListener::onContact(const rp3d::CollisionCallback::CallbackData& callbackData)
	{
		if (Owner == nullptr)
			return;

		const auto count = callbackData.getNbContactPairs();
		for (std::uint32_t index = 0; index < count; ++index)
		{
			const rp3d::CollisionCallback::ContactPair contact = callbackData.getContactPair(index);
			const auto first = Owner->Handles.find(contact.getBody1());
			const auto second = Owner->Handles.find(contact.getBody2());
			if (first == Owner->Handles.end() || second == Owner->Handles.end())
				continue;

			const BodyPair pair = OrderedPair(first->second, second->second);
			if (contact.getEventType() == rp3d::CollisionCallback::ContactPair::EventType::ContactExit)
				Owner->ContactPairs.erase(pair);
			else
				Owner->ContactPairs.insert(pair);
		}
	}

	void PhysicsWorld::World::TriggerListener::onTrigger(const rp3d::OverlapCallback::CallbackData& callbackData)
	{
		if (Owner == nullptr)
			return;

		const auto count = callbackData.getNbOverlappingPairs();
		for (std::uint32_t index = 0; index < count; ++index)
		{
			const rp3d::OverlapCallback::OverlapPair overlap = callbackData.getOverlappingPair(index);
			const auto first = Owner->Handles.find(overlap.getBody1());
			const auto second = Owner->Handles.find(overlap.getBody2());
			if (first == Owner->Handles.end() || second == Owner->Handles.end())
				continue;

			const BodyPair pair = OrderedPair(first->second, second->second);
			if (overlap.getEventType() == rp3d::OverlapCallback::OverlapPair::EventType::OverlapExit)
				Owner->TriggerPairs.erase(pair);
			else
				Owner->TriggerPairs.insert(pair);
		}
	}

	Record* PhysicsWorld::World::Find(PhysicsBody body)
	{
		const std::uint32_t index = static_cast<std::uint32_t>(body.GetKey());
		if (!body.IsValid() || index >= Records.size())
			return nullptr;

		Record& record = Records[index];
		if (!record.Alive || record.Handle != body || record.Native == nullptr)
			return nullptr;
		return &record;
	}

	const Record* PhysicsWorld::World::Find(PhysicsBody body) const
	{
		const std::uint32_t index = static_cast<std::uint32_t>(body.GetKey());
		if (!body.IsValid() || index >= Records.size())
			return nullptr;

		const Record& record = Records[index];
		if (!record.Alive || record.Handle != body || record.Native == nullptr)
			return nullptr;
		return &record;
	}

	void ApplyMass(Record& record)
	{
		if (record.Native == nullptr)
			return;

		const float mass = NativeMass(record);
		rp3d::decimal volume = 0.0f;
		for (const OwnedShape& owned : record.Shapes)
		{
			if (owned.Shape != nullptr)
				volume += owned.Shape->getVolume();
		}

		if (volume > 0.0f)
		{
			const rp3d::decimal density = static_cast<rp3d::decimal>(mass) / volume;
			const auto colliderCount = record.Native->getNbColliders();
			for (std::uint32_t index = 0; index < colliderCount; ++index)
				record.Native->getCollider(index)->getMaterial().setMassDensity(density);
			record.Native->updateMassPropertiesFromColliders();
		}

		record.Native->setMass(static_cast<rp3d::decimal>(mass));
	}

	void PhysicsWorld::World::ClearColliderShapes(Record& record)
	{
		if (record.Native != nullptr)
		{
			while (record.Native->getNbColliders() > 0)
			{
				const auto last = record.Native->getNbColliders() - 1;
				record.Native->removeCollider(record.Native->getCollider(last));
			}
		}

		for (OwnedShape& owned : record.Shapes)
			DestroyShape(owned);
		record.Shapes.clear();
	}

	namespace
	{

		void AddCollider(Record& record, OwnedShape::Kind kind, rp3d::CollisionShape* shape,
						 const ColliderMaterial& material, Vector3 offset, Vector3 scale)
		{
			if (shape == nullptr || record.Native == nullptr)
				return;

			const rp3d::Transform local(ScaledOffset(offset, scale), rp3d::Quaternion::identity());
			rp3d::Collider* collider = record.Native->addCollider(shape, local);
			if (collider != nullptr)
			{
				rp3d::Material& nativeMaterial = collider->getMaterial();
				nativeMaterial.setFrictionCoefficient(std::max(material.Friction, 0.0f));
				nativeMaterial.setBounciness(std::clamp(material.Restitution, 0.0f, 1.0f));
				if (material.IsTrigger)
					collider->setIsTrigger(true);
			}

			OwnedShape owned;
			owned.ShapeKind = kind;
			owned.Shape = shape;
			record.Shapes.push_back(owned);
		}

		class ClosestRaycast : public rp3d::RaycastCallback
		{
		public:
			rp3d::decimal notifyRaycastHit(const rp3d::RaycastInfo& info) override
			{
				if (!m_Hit || info.hitFraction < m_Fraction)
				{
					m_Hit = true;
					m_Fraction = info.hitFraction;
					m_Point = info.worldPoint;
					m_Normal = info.worldNormal;
					m_Body = info.body;
				}

				return info.hitFraction;
			}

			bool m_Hit = false;
			rp3d::decimal m_Fraction = 1.0f;
			rp3d::Vector3 m_Point;
			rp3d::Vector3 m_Normal;
			rp3d::Body* m_Body = nullptr;
		};

	} // namespace

	PhysicsWorld::PhysicsWorld() : m_World(std::make_unique<World>()) {}

	PhysicsWorld::~PhysicsWorld() = default;

	void PhysicsWorld::SetGravity(Vector3 gravity)
	{
		if (m_World->Native != nullptr)
			m_World->Native->setGravity(ToVector(gravity));
	}

	Vector3 PhysicsWorld::GetGravity() const
	{
		if (m_World->Native == nullptr)
			return Vector3(0.0f);
		return FromVector(m_World->Native->getGravity());
	}

	PhysicsBody PhysicsWorld::CreateBody(const TransformComponent& transform, const RigidBodyComponent& body)
	{
		if (m_World->Native == nullptr)
			return {};

		std::uint32_t index = 0;
		if (!m_World->FreeIndices.empty())
		{
			index = m_World->FreeIndices.back();
			m_World->FreeIndices.pop_back();
		}
		else
		{
			m_World->Records.emplace_back();
			index = static_cast<std::uint32_t>(m_World->Records.size() - 1);
		}

		Record& record = m_World->Records[index];
		if (record.Generation == 0)
			record.Generation = 1;

		PhysicsBody handle;
		handle.m_Index = index;
		handle.m_Generation = record.Generation;
		record.Handle = handle;
		record.Alive = true;
		record.Mass = body.Mass;
		record.Type = body.Type;
		record.Shapes.clear();
		record.Native = m_World->Native->createRigidBody(ToTransform(transform));
		if (record.Native == nullptr)
		{
			record.Alive = false;
			record.Handle = {};
			m_World->FreeIndices.push_back(index);
			return {};
		}

		m_World->Handles[record.Native] = handle;
		ApplyBody(handle, body);
		SetLinearVelocity(handle, body.LinearVelocity);
		SetAngularVelocity(handle, body.AngularVelocity);
		return handle;
	}

	void PhysicsWorld::DestroyBody(PhysicsBody body)
	{
		Record* record = m_World->Find(body);
		if (record == nullptr)
			return;

		m_World->ErasePairs(m_World->TriggerPairs, body.GetKey());
		m_World->ErasePairs(m_World->ContactPairs, body.GetKey());
		m_World->Handles.erase(record->Native);
		m_World->ClearColliderShapes(*record);
		if (m_World->Native != nullptr)
			m_World->Native->destroyRigidBody(record->Native);

		const std::uint32_t index = static_cast<std::uint32_t>(body.GetKey());
		record->Native = nullptr;
		record->Alive = false;
		record->Handle = {};
		record->Shapes.clear();
		record->Generation += 1;
		if (record->Generation == 0)
			record->Generation = 1;
		m_World->FreeIndices.push_back(index);
	}

	bool PhysicsWorld::IsAlive(PhysicsBody body) const
	{
		return m_World->Find(body) != nullptr;
	}

	void PhysicsWorld::ApplyBody(PhysicsBody body, const RigidBodyComponent& description)
	{
		Record* record = m_World->Find(body);
		if (record == nullptr)
			return;

		record->Mass = description.Mass;
		record->Type = description.Type;
		record->Native->setType(ToNativeType(description.Type));
		record->Native->setLinearDamping(std::max(description.LinearDamping, 0.0f));
		record->Native->setAngularDamping(std::max(description.AngularDamping, 0.0f));
		record->Native->enableGravity(description.GravityEnabled);
		const rp3d::Vector3 rotationLock =
			description.RotationLocked ? rp3d::Vector3(0.0f, 0.0f, 0.0f) : rp3d::Vector3(1.0f, 1.0f, 1.0f);
		record->Native->setAngularLockAxisFactor(rotationLock);
		ApplyMass(*record);
		Wake(record->Native);
	}

	void PhysicsWorld::SetColliders(PhysicsBody body, const BoxColliderComponent* box,
									const SphereColliderComponent* sphere, const CapsuleColliderComponent* capsule,
									Vector3 scale)
	{
		Record* record = m_World->Find(body);
		if (record == nullptr)
			return;

		m_World->ClearColliderShapes(*record);

		if (box != nullptr)
		{
			const rp3d::Vector3 halfExtents(ScaledExtent(box->HalfExtents.x, scale.x),
											ScaledExtent(box->HalfExtents.y, scale.y),
											ScaledExtent(box->HalfExtents.z, scale.z));
			AddCollider(*record, OwnedShape::Kind::Box, m_World->Common.createBoxShape(halfExtents), *box, box->Offset,
						scale);
		}

		if (sphere != nullptr)
		{
			const float uniform = std::max(std::fabs(scale.x), std::max(std::fabs(scale.y), std::fabs(scale.z)));
			AddCollider(*record, OwnedShape::Kind::Sphere,
						m_World->Common.createSphereShape(ScaledExtent(sphere->Radius, uniform)), *sphere,
						sphere->Offset, scale);
		}

		if (capsule != nullptr)
		{
			const float horizontal = std::max(std::fabs(scale.x), std::fabs(scale.z));
			AddCollider(*record, OwnedShape::Kind::Capsule,
						m_World->Common.createCapsuleShape(ScaledExtent(capsule->Radius, horizontal),
														   ScaledExtent(capsule->Height, scale.y)),
						*capsule, capsule->Offset, scale);
		}

		ApplyMass(*record);
		Wake(record->Native);
	}

	void PhysicsWorld::SetMass(PhysicsBody body, float mass)
	{
		Record* record = m_World->Find(body);
		if (record == nullptr)
			return;

		record->Mass = mass;
		ApplyMass(*record);
		Wake(record->Native);
	}

	void PhysicsWorld::SetTransform(PhysicsBody body, const TransformComponent& transform)
	{
		Record* record = m_World->Find(body);
		if (record == nullptr)
			return;

		record->Native->setTransform(ToTransform(transform));
		Wake(record->Native);
	}

	TransformComponent PhysicsWorld::GetTransform(PhysicsBody body) const
	{
		const Record* record = m_World->Find(body);
		TransformComponent transform;
		if (record == nullptr)
			return transform;

		const rp3d::Transform& native = record->Native->getTransform();
		transform.Translation = FromVector(native.getPosition());
		transform.Rotation = FromQuaternion(native.getOrientation());
		return transform;
	}

	void PhysicsWorld::SetLinearVelocity(PhysicsBody body, Vector3 velocity)
	{
		Record* record = m_World->Find(body);
		if (record == nullptr)
			return;

		record->Native->setLinearVelocity(ToVector(velocity));
		Wake(record->Native);
	}

	Vector3 PhysicsWorld::GetLinearVelocity(PhysicsBody body) const
	{
		const Record* record = m_World->Find(body);
		if (record == nullptr)
			return Vector3(0.0f);
		return FromVector(record->Native->getLinearVelocity());
	}

	void PhysicsWorld::SetAngularVelocity(PhysicsBody body, Vector3 velocity)
	{
		Record* record = m_World->Find(body);
		if (record == nullptr)
			return;

		record->Native->setAngularVelocity(ToVector(velocity));
		Wake(record->Native);
	}

	Vector3 PhysicsWorld::GetAngularVelocity(PhysicsBody body) const
	{
		const Record* record = m_World->Find(body);
		if (record == nullptr)
			return Vector3(0.0f);
		return FromVector(record->Native->getAngularVelocity());
	}

	void PhysicsWorld::AddForce(PhysicsBody body, Vector3 force)
	{
		Record* record = m_World->Find(body);
		if (record == nullptr)
			return;

		record->Native->applyWorldForceAtCenterOfMass(ToVector(force));
		Wake(record->Native);
	}

	void PhysicsWorld::AddImpulse(PhysicsBody body, Vector3 impulse)
	{
		Record* record = m_World->Find(body);
		if (record == nullptr || record->Type != BodyType::Dynamic)
			return;

		const float mass = NativeMass(*record);
		if (mass <= 0.0f)
			return;

		const Vector3 velocity = FromVector(record->Native->getLinearVelocity()) + (impulse / mass);
		record->Native->setLinearVelocity(ToVector(velocity));
		Wake(record->Native);
	}

	void PhysicsWorld::Step(float seconds)
	{
		if (m_World->Native == nullptr || seconds <= 0.0f)
			return;
		m_World->Native->update(seconds);
	}

	bool PhysicsWorld::AreOverlapping(PhysicsBody first, PhysicsBody second)
	{
		Record* firstRecord = m_World->Find(first);
		Record* secondRecord = m_World->Find(second);
		if (firstRecord == nullptr || secondRecord == nullptr || first == second)
			return false;
		return m_World->ContactPairs.find(OrderedPair(first, second)) != m_World->ContactPairs.end();
	}

	bool PhysicsWorld::IsTriggerOverlapping(PhysicsBody first, PhysicsBody second) const
	{
		if (m_World->Find(first) == nullptr || m_World->Find(second) == nullptr || first == second)
			return false;
		return m_World->TriggerPairs.find(OrderedPair(first, second)) != m_World->TriggerPairs.end();
	}

	std::optional<PhysicsRaycastHit> PhysicsWorld::Raycast(Vector3 origin, Vector3 direction, float maxDistance) const
	{
		if (m_World->Native == nullptr || maxDistance <= 0.0f)
			return std::nullopt;

		const float length = glm::length(direction);
		if (length <= 1.0e-6f)
			return std::nullopt;

		const Vector3 normalized = direction / length;
		const Vector3 end = origin + normalized * maxDistance;
		const rp3d::Ray ray(ToVector(origin), ToVector(end));
		ClosestRaycast callback;
		m_World->Native->raycast(ray, &callback);
		if (!callback.m_Hit || callback.m_Body == nullptr)
			return std::nullopt;

		const auto found = m_World->Handles.find(callback.m_Body);
		if (found == m_World->Handles.end())
			return std::nullopt;

		PhysicsRaycastHit hit;
		hit.Body = found->second;
		hit.Point = FromVector(callback.m_Point);
		hit.Normal = SafeNormalize(FromVector(callback.m_Normal), Vector3(0.0f, 1.0f, 0.0f));
		hit.Distance = std::max(callback.m_Fraction, 0.0f) * maxDistance;
		return hit;
	}

} // namespace Tension
