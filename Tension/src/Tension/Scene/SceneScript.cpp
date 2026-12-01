#include "Tension/Scene/Scene.h"

#include "Tension/Core/Assert.h"
#include "Tension/Core/Log.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>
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

		// Reads a number argument, or fallback when the argument is missing.
		float NumberOr(ScriptCall& call, int index, float fallback)
		{
			return call.IsNumber(index) ? static_cast<float>(call.GetNumber(index)) : fallback;
		}

		std::optional<Key> ReadKey(ScriptCall& call)
		{
			if (!call.IsString(0))
				return std::nullopt;
			return InputState::KeyFromName(call.GetString(0));
		}

		std::optional<MouseButton> ReadButton(ScriptCall& call)
		{
			if (call.IsString(0))
				return InputState::MouseButtonFromName(call.GetString(0));
			if (call.IsNumber(0))
			{
				const std::int64_t index = call.GetInteger(0);
				if (index >= 0 && index < static_cast<std::int64_t>(MouseButton::Count))
					return static_cast<MouseButton>(index);
			}
			return std::nullopt;
		}

		void IsKeyDown(ScriptCall& call, void* userData)
		{
			const std::optional<Key> key = ReadKey(call);
			call.PushBoolean(key.has_value() && Owner(userData)->GetInput().IsKeyDown(*key));
		}

		void IsKeyPressed(ScriptCall& call, void* userData)
		{
			const std::optional<Key> key = ReadKey(call);
			call.PushBoolean(key.has_value() && Owner(userData)->GetInput().WasKeyPressed(*key));
		}

		void IsKeyReleased(ScriptCall& call, void* userData)
		{
			const std::optional<Key> key = ReadKey(call);
			call.PushBoolean(key.has_value() && Owner(userData)->GetInput().WasKeyReleased(*key));
		}

		void IsMouseDown(ScriptCall& call, void* userData)
		{
			const std::optional<MouseButton> button = ReadButton(call);
			call.PushBoolean(button.has_value() && Owner(userData)->GetInput().IsMouseDown(*button));
		}

		void IsMousePressed(ScriptCall& call, void* userData)
		{
			const std::optional<MouseButton> button = ReadButton(call);
			call.PushBoolean(button.has_value() && Owner(userData)->GetInput().WasMousePressed(*button));
		}

		void IsMouseReleased(ScriptCall& call, void* userData)
		{
			const std::optional<MouseButton> button = ReadButton(call);
			call.PushBoolean(button.has_value() && Owner(userData)->GetInput().WasMouseReleased(*button));
		}

		void GetMousePosition(ScriptCall& call, void* userData)
		{
			const Vector2 position = Owner(userData)->GetInput().GetMousePosition();
			call.PushNumber(position.x);
			call.PushNumber(position.y);
		}

		void GetMouseDelta(ScriptCall& call, void* userData)
		{
			const Vector2 delta = Owner(userData)->GetInput().GetMouseDelta();
			call.PushNumber(delta.x);
			call.PushNumber(delta.y);
		}

		void GetScroll(ScriptCall& call, void* userData)
		{
			call.PushNumber(Owner(userData)->GetInput().GetScroll());
		}

		void GetTime(ScriptCall& call, void* userData)
		{
			call.PushNumber(Owner(userData)->GetTime());
		}

		void GetScreenSize(ScriptCall& call, void* userData)
		{
			const Vector2 size = Owner(userData)->GetViewSize();
			call.PushNumber(size.x);
			call.PushNumber(size.y);
		}

		void WriteLog(ScriptCall& call, void* userData)
		{
			(void)userData;
			std::string line;
			for (int index = 0; index < call.GetArgumentCount(); ++index)
			{
				if (index > 0)
					line += " ";
				line += call.ToText(index);
			}
			TN_INFO("{}", line);
		}

		Vector4 ReadColor(ScriptCall& call, int first, Vector4 fallback)
		{
			return Vector4(NumberOr(call, first, fallback.r), NumberOr(call, first + 1, fallback.g),
						   NumberOr(call, first + 2, fallback.b), NumberOr(call, first + 3, fallback.a));
		}

		void DrawText(ScriptCall& call, void* userData)
		{
			if (call.GetArgumentCount() < 3 || !call.IsNumber(1) || !call.IsNumber(2))
				return;
			UiCommand command;
			command.Type = UiCommand::Kind::Text;
			command.Text = call.ToText(0);
			command.Position = Vector2(NumberOr(call, 1, 0.0f), NumberOr(call, 2, 0.0f));
			command.FontSize = std::max(NumberOr(call, 3, 24.0f), 1.0f);
			command.Color = ReadColor(call, 4, Vector4(1.0f));
			command.Align = std::clamp(NumberOr(call, 8, 0.0f), 0.0f, 1.0f);
			Owner(userData)->DrawUi(std::move(command));
		}

		void DrawRect(ScriptCall& call, void* userData)
		{
			if (!call.IsNumber(0) || !call.IsNumber(1) || !call.IsNumber(2) || !call.IsNumber(3))
				return;
			UiCommand command;
			command.Type = UiCommand::Kind::Rect;
			command.Position = Vector2(NumberOr(call, 0, 0.0f), NumberOr(call, 1, 0.0f));
			command.Size = Vector2(NumberOr(call, 2, 0.0f), NumberOr(call, 3, 0.0f));
			command.Color = ReadColor(call, 4, Vector4(1.0f));
			Owner(userData)->DrawUi(std::move(command));
		}

		void PlaySound(ScriptCall& call, void* userData)
		{
			if (!call.IsString(0))
				return;
			SoundRequest request;
			request.Path = call.GetString(0);
			request.Volume = std::clamp(NumberOr(call, 1, 1.0f), 0.0f, 1.0f);
			request.Loop = call.IsBoolean(2) && call.GetBoolean(2);
			Owner(userData)->RequestSound(std::move(request));
		}

		void Quit(ScriptCall& call, void* userData)
		{
			(void)call;
			Owner(userData)->RequestQuit();
		}

		void LoadScene(ScriptCall& call, void* userData)
		{
			if (call.IsString(0))
				Owner(userData)->RequestScene(call.GetString(0));
		}

		void PushAxis(ScriptCall& call, void* userData, Vector3 localAxis)
		{
			Entity entity;
			Scene* scene = Owner(userData);
			if (!ReadLive(call, *scene, entity))
			{
				call.PushNil();
				return;
			}
			const TransformComponent* transform = scene->TryGetComponent<TransformComponent>(entity);
			PushVector(call, glm::normalize(transform->Rotation * localAxis));
		}

		void GetForward(ScriptCall& call, void* userData)
		{
			PushAxis(call, userData, Vector3(0.0f, 0.0f, -1.0f));
		}

		void GetRight(ScriptCall& call, void* userData)
		{
			PushAxis(call, userData, Vector3(1.0f, 0.0f, 0.0f));
		}

		void GetUp(ScriptCall& call, void* userData)
		{
			PushAxis(call, userData, Vector3(0.0f, 1.0f, 0.0f));
		}

		void LookAt(ScriptCall& call, void* userData)
		{
			Entity entity;
			Scene* scene = Owner(userData);
			const std::optional<Vector3> target = ReadVector(call, 1);
			if (!ReadLive(call, *scene, entity) || !target.has_value())
				return;
			const TransformComponent* transform = scene->TryGetComponent<TransformComponent>(entity);
			const Vector3 direction = *target - transform->Translation;
			if (glm::length(direction) < 1.0e-6f)
				return;
			const Vector3 forward = glm::normalize(direction);
			const Vector3 up = std::abs(forward.y) > 0.999f ? Vector3(0.0f, 0.0f, 1.0f) : Vector3(0.0f, 1.0f, 0.0f);
			scene->SetRotationEuler(entity, glm::eulerAngles(glm::quatLookAtRH(forward, up)));
		}

		MaterialComponent* EnsureMaterial(Scene& scene, Entity entity)
		{
			if (MaterialComponent* material = scene.TryGetComponent<MaterialComponent>(entity))
				return material;
			return &scene.AddComponent(entity, MaterialComponent{});
		}

		void SetColor(ScriptCall& call, void* userData)
		{
			Entity entity;
			Scene* scene = Owner(userData);
			if (!ReadLive(call, *scene, entity) || !call.IsNumber(1) || !call.IsNumber(2) || !call.IsNumber(3))
				return;
			MaterialComponent* material = EnsureMaterial(*scene, entity);
			material->BaseColorFactor = ReadColor(call, 1, Vector4(1.0f));
		}

		void GetColor(ScriptCall& call, void* userData)
		{
			Entity entity;
			Scene* scene = Owner(userData);
			if (!ReadLive(call, *scene, entity))
			{
				call.PushNil();
				return;
			}
			const MaterialComponent* material = scene->TryGetComponent<MaterialComponent>(entity);
			const Vector4 color = material != nullptr ? material->BaseColorFactor : Vector4(1.0f);
			call.PushNumber(color.r);
			call.PushNumber(color.g);
			call.PushNumber(color.b);
			call.PushNumber(color.a);
		}

		void SetEmissive(ScriptCall& call, void* userData)
		{
			Entity entity;
			Scene* scene = Owner(userData);
			const std::optional<Vector3> emissive = ReadVector(call, 1);
			if (!ReadLive(call, *scene, entity) || !emissive.has_value())
				return;
			EnsureMaterial(*scene, entity)->EmissiveFactor = glm::max(*emissive, Vector3(0.0f));
		}

		void SetMaterial(ScriptCall& call, void* userData)
		{
			Entity entity;
			Scene* scene = Owner(userData);
			if (!ReadLive(call, *scene, entity) || !call.IsNumber(1) || !call.IsNumber(2))
				return;
			MaterialComponent* material = EnsureMaterial(*scene, entity);
			material->MetallicFactor = std::clamp(NumberOr(call, 1, 0.0f), 0.0f, 1.0f);
			material->RoughnessFactor = std::clamp(NumberOr(call, 2, 0.5f), 0.0f, 1.0f);
		}

		void SetLightColor(ScriptCall& call, void* userData)
		{
			Entity entity;
			Scene* scene = Owner(userData);
			const std::optional<Vector3> color = ReadVector(call, 1);
			if (!ReadLive(call, *scene, entity) || !color.has_value())
				return;
			if (auto* light = scene->TryGetComponent<DirectionalLightComponent>(entity))
				light->Color = *color;
			if (auto* light = scene->TryGetComponent<PointLightComponent>(entity))
				light->Color = *color;
			if (auto* light = scene->TryGetComponent<SpotLightComponent>(entity))
				light->Color = *color;
		}

		void SetLightIntensity(ScriptCall& call, void* userData)
		{
			Entity entity;
			Scene* scene = Owner(userData);
			if (!ReadLive(call, *scene, entity) || !call.IsNumber(1))
				return;
			const float intensity = std::max(NumberOr(call, 1, 0.0f), 0.0f);
			if (auto* light = scene->TryGetComponent<DirectionalLightComponent>(entity))
				light->Intensity = intensity;
			if (auto* light = scene->TryGetComponent<PointLightComponent>(entity))
				light->Intensity = intensity;
			if (auto* light = scene->TryGetComponent<SpotLightComponent>(entity))
				light->Intensity = intensity;
		}

	} // namespace

	void BindSceneScript(Scene& scene, ScriptHost& host)
	{
		const std::vector<ScriptBinding> bindings = {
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
			{"IsKeyDown", &IsKeyDown, &scene},
			{"IsKeyPressed", &IsKeyPressed, &scene},
			{"IsKeyReleased", &IsKeyReleased, &scene},
			{"IsMouseDown", &IsMouseDown, &scene},
			{"IsMousePressed", &IsMousePressed, &scene},
			{"IsMouseReleased", &IsMouseReleased, &scene},
			{"GetMousePosition", &GetMousePosition, &scene},
			{"GetMouseDelta", &GetMouseDelta, &scene},
			{"GetScroll", &GetScroll, &scene},
			{"GetTime", &GetTime, &scene},
			{"GetScreenSize", &GetScreenSize, &scene},
			{"Log", &WriteLog, &scene},
			{"DrawText", &DrawText, &scene},
			{"DrawRect", &DrawRect, &scene},
			{"PlaySound", &PlaySound, &scene},
			{"Quit", &Quit, &scene},
			{"LoadScene", &LoadScene, &scene},
			{"GetForward", &GetForward, &scene},
			{"GetRight", &GetRight, &scene},
			{"GetUp", &GetUp, &scene},
			{"LookAt", &LookAt, &scene},
			{"SetColor", &SetColor, &scene},
			{"GetColor", &GetColor, &scene},
			{"SetEmissive", &SetEmissive, &scene},
			{"SetMaterial", &SetMaterial, &scene},
			{"SetLightColor", &SetLightColor, &scene},
			{"SetLightIntensity", &SetLightIntensity, &scene},
		};

		if (!host.BindNatives(bindings))
			Assert::Fail("Scene::BindScriptApi", __FILE__, __LINE__, host.GetLastError());
	}

	void Scene::BindScriptApi()
	{
		BindSceneScript(*this, m_ScriptHost);
	}

} // namespace Tension
