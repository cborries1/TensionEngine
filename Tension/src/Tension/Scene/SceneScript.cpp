#include "Tension/Scene/Scene.h"

#include "Tension/Core/Assert.h"

#include <array>
#include <optional>
#include <string>

namespace Tension
{

	namespace
	{

		Scene* Owner(void* userData)
		{
			return static_cast<Scene*>(userData);
		}

		bool ReadEntity(ScriptCall& call, int index, Entity& entity)
		{
			if (!call.IsNumber(index))
				return false;
			entity = UnpackEntity(static_cast<std::uint64_t>(call.GetInteger(index)));
			return entity.IsValid();
		}

		void PushEntity(ScriptCall& call, Entity entity)
		{
			if (!entity)
			{
				call.PushNil();
				return;
			}

			call.PushInteger(static_cast<std::int64_t>(PackEntity(entity)));
		}

		std::optional<Vector3> ReadVector(ScriptCall& call, int first)
		{
			if (!call.IsNumber(first) || !call.IsNumber(first + 1) || !call.IsNumber(first + 2))
				return std::nullopt;
			return Vector3(static_cast<float>(call.GetNumber(first)), static_cast<float>(call.GetNumber(first + 1)),
						   static_cast<float>(call.GetNumber(first + 2)));
		}

		void PushVector(ScriptCall& call, Vector3 value)
		{
			call.PushNumber(value.x);
			call.PushNumber(value.y);
			call.PushNumber(value.z);
		}

		const char* BodyTypeName(BodyType type)
		{
			switch (type)
			{
				case BodyType::Static:
					return "static";
				case BodyType::Kinematic:
					return "kinematic";
				case BodyType::Dynamic:
					return "dynamic";
			}

			return "dynamic";
		}

		std::optional<BodyType> ParseBodyType(std::string_view name)
		{
			if (name == "static")
				return BodyType::Static;
			if (name == "kinematic")
				return BodyType::Kinematic;
			if (name == "dynamic")
				return BodyType::Dynamic;
			return std::nullopt;
		}

		bool ReadLive(ScriptCall& call, Scene& scene, Entity& entity)
		{
			return ReadEntity(call, 0, entity) && scene.IsAlive(entity);
		}

		void CreateEntity(ScriptCall& call, void* userData)
		{
			std::string tag = "Entity";
			if (call.IsString(0))
				tag = call.GetString(0);
			PushEntity(call, Owner(userData)->CreateEntity(std::move(tag)));
		}

		void DestroyEntity(ScriptCall& call, void* userData)
		{
			Entity entity;
			if (!ReadEntity(call, 0, entity))
				return;
			Owner(userData)->DestroyEntity(entity);
		}

		void SpawnEntity(ScriptCall& call, void* userData)
		{
			Entity entity;
			if (!ReadEntity(call, 0, entity))
			{
				call.PushNil();
				return;
			}
			PushEntity(call, Owner(userData)->SpawnEntity(entity));
		}

		void SpawnPrefab(ScriptCall& call, void* userData)
		{
			if (!call.IsString(0))
			{
				call.PushNil();
				return;
			}
			PushEntity(call, Owner(userData)->SpawnPrefab(call.GetString(0)));
		}

		void IsAlive(ScriptCall& call, void* userData)
		{
			Entity entity;
			call.PushBoolean(ReadEntity(call, 0, entity) && Owner(userData)->IsAlive(entity));
		}

		void FindEntity(ScriptCall& call, void* userData)
		{
			if (!call.IsString(0))
			{
				call.PushNil();
				return;
			}
			PushEntity(call, Owner(userData)->FindEntity(call.GetString(0)));
		}

		void GetTag(ScriptCall& call, void* userData)
		{
			Entity entity;
			Scene* scene = Owner(userData);
			if (!ReadLive(call, *scene, entity))
			{
				call.PushNil();
				return;
			}
			call.PushString(scene->GetTag(entity));
		}

		void SetTag(ScriptCall& call, void* userData)
		{
			Entity entity;
			if (!ReadEntity(call, 0, entity) || !call.IsString(1))
				return;
			Owner(userData)->SetTag(entity, call.GetString(1));
		}

		void GetPosition(ScriptCall& call, void* userData)
		{
			Entity entity;
			Scene* scene = Owner(userData);
			if (!ReadLive(call, *scene, entity))
			{
				call.PushNil();
				return;
			}
			PushVector(call, scene->GetTranslation(entity));
		}

		void SetPosition(ScriptCall& call, void* userData)
		{
			Entity entity;
			const std::optional<Vector3> position = ReadVector(call, 1);
			if (!ReadEntity(call, 0, entity) || !position.has_value())
				return;
			Owner(userData)->SetTranslation(entity, *position);
		}

		void GetRotation(ScriptCall& call, void* userData)
		{
			Entity entity;
			Scene* scene = Owner(userData);
			if (!ReadLive(call, *scene, entity))
			{
				call.PushNil();
				return;
			}
			PushVector(call, scene->GetRotationEuler(entity));
		}

		void SetRotation(ScriptCall& call, void* userData)
		{
			Entity entity;
			const std::optional<Vector3> rotation = ReadVector(call, 1);
			if (!ReadEntity(call, 0, entity) || !rotation.has_value())
				return;
			Owner(userData)->SetRotationEuler(entity, *rotation);
		}

		void GetScale(ScriptCall& call, void* userData)
		{
			Entity entity;
			Scene* scene = Owner(userData);
			if (!ReadLive(call, *scene, entity))
			{
				call.PushNil();
				return;
			}
			PushVector(call, scene->GetScale(entity));
		}

		void SetScale(ScriptCall& call, void* userData)
		{
			Entity entity;
			const std::optional<Vector3> scale = ReadVector(call, 1);
			if (!ReadEntity(call, 0, entity) || !scale.has_value())
				return;
			Owner(userData)->SetScale(entity, *scale);
		}

		void AddRigidBody(ScriptCall& call, void* userData)
		{
			Entity entity;
			if (!ReadEntity(call, 0, entity) || !call.IsString(1))
				return;
			const std::optional<BodyType> type = ParseBodyType(call.GetString(1));
			if (!type.has_value())
				return;
			Owner(userData)->AddRigidBody(entity, *type);
		}

		void SetBodyType(ScriptCall& call, void* userData)
		{
			Entity entity;
			if (!ReadEntity(call, 0, entity) || !call.IsString(1))
				return;
			const std::optional<BodyType> type = ParseBodyType(call.GetString(1));
			if (!type.has_value())
				return;
			Owner(userData)->SetBodyType(entity, *type);
		}

		void GetBodyType(ScriptCall& call, void* userData)
		{
			Entity entity;
			Scene* scene = Owner(userData);
			if (!ReadLive(call, *scene, entity) || scene->TryGetComponent<RigidBodyComponent>(entity) == nullptr)
			{
				call.PushNil();
				return;
			}
			call.PushString(BodyTypeName(scene->GetBodyType(entity)));
		}

		void RemoveRigidBody(ScriptCall& call, void* userData)
		{
			Entity entity;
			if (!ReadEntity(call, 0, entity))
				return;
			Owner(userData)->RemoveComponent<RigidBodyComponent>(entity);
		}

		void SetMass(ScriptCall& call, void* userData)
		{
			Entity entity;
			if (!ReadEntity(call, 0, entity) || !call.IsNumber(1))
				return;
			Owner(userData)->SetMass(entity, static_cast<float>(call.GetNumber(1)));
		}

		void GetMass(ScriptCall& call, void* userData)
		{
			Entity entity;
			Scene* scene = Owner(userData);
			if (!ReadLive(call, *scene, entity) || scene->TryGetComponent<RigidBodyComponent>(entity) == nullptr)
			{
				call.PushNil();
				return;
			}
			call.PushNumber(scene->GetMass(entity));
		}

		void SetLinearDamping(ScriptCall& call, void* userData)
		{
			Entity entity;
			if (!ReadEntity(call, 0, entity) || !call.IsNumber(1))
				return;
			Owner(userData)->SetLinearDamping(entity, static_cast<float>(call.GetNumber(1)));
		}

		void SetAngularDamping(ScriptCall& call, void* userData)
		{
			Entity entity;
			if (!ReadEntity(call, 0, entity) || !call.IsNumber(1))
				return;
			Owner(userData)->SetAngularDamping(entity, static_cast<float>(call.GetNumber(1)));
		}

		void SetGravityEnabled(ScriptCall& call, void* userData)
		{
			Entity entity;
			if (!ReadEntity(call, 0, entity) || !call.IsBoolean(1))
				return;
			Owner(userData)->SetGravityEnabled(entity, call.GetBoolean(1));
		}

		void SetRotationLocked(ScriptCall& call, void* userData)
		{
			Entity entity;
			if (!ReadEntity(call, 0, entity) || !call.IsBoolean(1))
				return;
			Owner(userData)->SetRotationLocked(entity, call.GetBoolean(1));
		}

		void GetLinearVelocity(ScriptCall& call, void* userData)
		{
			Entity entity;
			Scene* scene = Owner(userData);
			if (!ReadLive(call, *scene, entity) || scene->TryGetComponent<RigidBodyComponent>(entity) == nullptr)
			{
				call.PushNil();
				return;
			}
			PushVector(call, scene->GetLinearVelocity(entity));
		}

		void SetLinearVelocity(ScriptCall& call, void* userData)
		{
			Entity entity;
			const std::optional<Vector3> velocity = ReadVector(call, 1);
			if (!ReadEntity(call, 0, entity) || !velocity.has_value())
				return;
			Owner(userData)->SetLinearVelocity(entity, *velocity);
		}

		void GetAngularVelocity(ScriptCall& call, void* userData)
		{
			Entity entity;
			Scene* scene = Owner(userData);
			if (!ReadLive(call, *scene, entity) || scene->TryGetComponent<RigidBodyComponent>(entity) == nullptr)
			{
				call.PushNil();
				return;
			}
			PushVector(call, scene->GetAngularVelocity(entity));
		}

		void SetAngularVelocity(ScriptCall& call, void* userData)
		{
			Entity entity;
			const std::optional<Vector3> velocity = ReadVector(call, 1);
			if (!ReadEntity(call, 0, entity) || !velocity.has_value())
				return;
			Owner(userData)->SetAngularVelocity(entity, *velocity);
		}

		void AddForce(ScriptCall& call, void* userData)
		{
			Entity entity;
			const std::optional<Vector3> force = ReadVector(call, 1);
			if (!ReadEntity(call, 0, entity) || !force.has_value())
				return;
			Owner(userData)->AddForce(entity, *force);
		}

		void AddImpulse(ScriptCall& call, void* userData)
		{
			Entity entity;
			const std::optional<Vector3> impulse = ReadVector(call, 1);
			if (!ReadEntity(call, 0, entity) || !impulse.has_value())
				return;
			Owner(userData)->AddImpulse(entity, *impulse);
		}

		void AddBoxCollider(ScriptCall& call, void* userData)
		{
			Entity entity;
			const std::optional<Vector3> halfExtents = ReadVector(call, 1);
			if (!ReadEntity(call, 0, entity) || !halfExtents.has_value())
				return;

			BoxColliderComponent box;
			box.HalfExtents = *halfExtents;
			if (call.IsNumber(4))
				box.Offset.x = static_cast<float>(call.GetNumber(4));
			if (call.IsNumber(5))
				box.Offset.y = static_cast<float>(call.GetNumber(5));
			if (call.IsNumber(6))
				box.Offset.z = static_cast<float>(call.GetNumber(6));
			if (call.IsNumber(7))
				box.Friction = static_cast<float>(call.GetNumber(7));
			if (call.IsNumber(8))
				box.Restitution = static_cast<float>(call.GetNumber(8));
			if (call.IsBoolean(9))
				box.IsTrigger = call.GetBoolean(9);
			Owner(userData)->SetBoxCollider(entity, box);
		}

		void AddSphereCollider(ScriptCall& call, void* userData)
		{
			Entity entity;
			if (!ReadEntity(call, 0, entity) || !call.IsNumber(1))
				return;

			SphereColliderComponent sphere;
			sphere.Radius = static_cast<float>(call.GetNumber(1));
			if (call.IsNumber(2))
				sphere.Offset.x = static_cast<float>(call.GetNumber(2));
			if (call.IsNumber(3))
				sphere.Offset.y = static_cast<float>(call.GetNumber(3));
			if (call.IsNumber(4))
				sphere.Offset.z = static_cast<float>(call.GetNumber(4));
			if (call.IsNumber(5))
				sphere.Friction = static_cast<float>(call.GetNumber(5));
			if (call.IsNumber(6))
				sphere.Restitution = static_cast<float>(call.GetNumber(6));
			if (call.IsBoolean(7))
				sphere.IsTrigger = call.GetBoolean(7);
			Owner(userData)->SetSphereCollider(entity, sphere);
		}

		void AddCapsuleCollider(ScriptCall& call, void* userData)
		{
			Entity entity;
			if (!ReadEntity(call, 0, entity) || !call.IsNumber(1) || !call.IsNumber(2))
				return;

			CapsuleColliderComponent capsule;
			capsule.Radius = static_cast<float>(call.GetNumber(1));
			capsule.Height = static_cast<float>(call.GetNumber(2));
			if (call.IsNumber(3))
				capsule.Offset.x = static_cast<float>(call.GetNumber(3));
			if (call.IsNumber(4))
				capsule.Offset.y = static_cast<float>(call.GetNumber(4));
			if (call.IsNumber(5))
				capsule.Offset.z = static_cast<float>(call.GetNumber(5));
			if (call.IsNumber(6))
				capsule.Friction = static_cast<float>(call.GetNumber(6));
			if (call.IsNumber(7))
				capsule.Restitution = static_cast<float>(call.GetNumber(7));
			if (call.IsBoolean(8))
				capsule.IsTrigger = call.GetBoolean(8);
			Owner(userData)->SetCapsuleCollider(entity, capsule);
		}

		void RemoveBoxCollider(ScriptCall& call, void* userData)
		{
			Entity entity;
			if (!ReadEntity(call, 0, entity))
				return;
			Owner(userData)->RemoveComponent<BoxColliderComponent>(entity);
		}

		void RemoveSphereCollider(ScriptCall& call, void* userData)
		{
			Entity entity;
			if (!ReadEntity(call, 0, entity))
				return;
			Owner(userData)->RemoveComponent<SphereColliderComponent>(entity);
		}

		void RemoveCapsuleCollider(ScriptCall& call, void* userData)
		{
			Entity entity;
			if (!ReadEntity(call, 0, entity))
				return;
			Owner(userData)->RemoveComponent<CapsuleColliderComponent>(entity);
		}

		void AreColliding(ScriptCall& call, void* userData)
		{
			Entity first;
			Entity second;
			if (!ReadEntity(call, 0, first) || !ReadEntity(call, 1, second))
			{
				call.PushBoolean(false);
				return;
			}
			call.PushBoolean(Owner(userData)->AreColliding(first, second));
		}

		void IsTriggerOverlapping(ScriptCall& call, void* userData)
		{
			Entity first;
			Entity second;
			if (!ReadEntity(call, 0, first) || !ReadEntity(call, 1, second))
			{
				call.PushBoolean(false);
				return;
			}
			call.PushBoolean(Owner(userData)->IsTriggerOverlapping(first, second));
		}

		void Raycast(ScriptCall& call, void* userData)
		{
			const std::optional<Vector3> origin = ReadVector(call, 0);
			const std::optional<Vector3> direction = ReadVector(call, 3);
			if (!origin.has_value() || !direction.has_value() || !call.IsNumber(6))
			{
				call.PushNil();
				return;
			}

			const std::optional<RaycastHit> hit =
				Owner(userData)->Raycast(*origin, *direction, static_cast<float>(call.GetNumber(6)));
			if (!hit.has_value())
			{
				call.PushNil();
				return;
			}

			PushEntity(call, hit->Target);
			PushVector(call, hit->Point);
			PushVector(call, hit->Normal);
			call.PushNumber(hit->Distance);
		}

		void SetGravity(ScriptCall& call, void* userData)
		{
			const std::optional<Vector3> gravity = ReadVector(call, 0);
			if (!gravity.has_value())
				return;
			Owner(userData)->SetGravity(*gravity);
		}

		void GetGravity(ScriptCall& call, void* userData)
		{
			PushVector(call, Owner(userData)->GetGravity());
		}

		void SetScript(ScriptCall& call, void* userData)
		{
			Entity entity;
			if (!ReadEntity(call, 0, entity) || !call.IsString(1))
			{
				call.PushBoolean(false);
				return;
			}

			Scene* scene = Owner(userData);
			if (!scene->IsAlive(entity))
			{
				call.PushBoolean(false);
				return;
			}

			scene->SetScript(entity, call.GetString(1));
			call.PushBoolean(true);
		}

	} // namespace

	void BindSceneScript(Scene& scene, ScriptHost& host)
	{
		const std::array<ScriptBinding, 42> bindings = {{
			{"CreateEntity", &CreateEntity, &scene},
			{"DestroyEntity", &DestroyEntity, &scene},
			{"SpawnEntity", &SpawnEntity, &scene},
			{"SpawnPrefab", &SpawnPrefab, &scene},
			{"IsAlive", &IsAlive, &scene},
			{"FindEntity", &FindEntity, &scene},
			{"GetTag", &GetTag, &scene},
			{"SetTag", &SetTag, &scene},
			{"GetPosition", &GetPosition, &scene},
			{"SetPosition", &SetPosition, &scene},
			{"GetRotation", &GetRotation, &scene},
			{"SetRotation", &SetRotation, &scene},
			{"GetScale", &GetScale, &scene},
			{"SetScale", &SetScale, &scene},
			{"AddRigidBody", &AddRigidBody, &scene},
			{"RemoveRigidBody", &RemoveRigidBody, &scene},
			{"GetBodyType", &GetBodyType, &scene},
			{"SetBodyType", &SetBodyType, &scene},
			{"GetMass", &GetMass, &scene},
			{"SetMass", &SetMass, &scene},
			{"SetLinearDamping", &SetLinearDamping, &scene},
			{"SetAngularDamping", &SetAngularDamping, &scene},
			{"SetGravityEnabled", &SetGravityEnabled, &scene},
			{"SetRotationLocked", &SetRotationLocked, &scene},
			{"GetLinearVelocity", &GetLinearVelocity, &scene},
			{"SetLinearVelocity", &SetLinearVelocity, &scene},
			{"GetAngularVelocity", &GetAngularVelocity, &scene},
			{"SetAngularVelocity", &SetAngularVelocity, &scene},
			{"AddForce", &AddForce, &scene},
			{"AddImpulse", &AddImpulse, &scene},
			{"AddBoxCollider", &AddBoxCollider, &scene},
			{"AddSphereCollider", &AddSphereCollider, &scene},
			{"AddCapsuleCollider", &AddCapsuleCollider, &scene},
			{"RemoveBoxCollider", &RemoveBoxCollider, &scene},
			{"RemoveSphereCollider", &RemoveSphereCollider, &scene},
			{"RemoveCapsuleCollider", &RemoveCapsuleCollider, &scene},
			{"AreColliding", &AreColliding, &scene},
			{"IsTriggerOverlapping", &IsTriggerOverlapping, &scene},
			{"Raycast", &Raycast, &scene},
			{"SetGravity", &SetGravity, &scene},
			{"GetGravity", &GetGravity, &scene},
			{"SetScript", &SetScript, &scene},
		}};

		if (!host.BindNatives(bindings))
			Assert::Fail("Scene::BindScriptApi", __FILE__, __LINE__, host.GetLastError());
	}

	void Scene::BindScriptApi()
	{
		BindSceneScript(*this, m_ScriptHost);
	}

} // namespace Tension
