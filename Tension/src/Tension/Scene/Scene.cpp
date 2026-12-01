#include "Tension/Scene/Scene.h"

#include "Tension/Core/Assert.h"
#include "Tension/Core/Log.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

namespace Tension
{

	namespace
	{

		std::size_t g_NextComponentType = 0;

		template <typename T> std::size_t ComponentTypeIndex()
		{
			static const std::size_t index = g_NextComponentType++;
			return index;
		}

		bool BodySettingsDiffer(const RigidBodyComponent& written, const RigidBodyComponent& current)
		{
			return written.Type != current.Type || written.Mass != current.Mass ||
				   written.LinearDamping != current.LinearDamping || written.AngularDamping != current.AngularDamping ||
				   written.GravityEnabled != current.GravityEnabled || written.RotationLocked != current.RotationLocked;
		}

		bool SameMaterial(const ColliderMaterial& first, const ColliderMaterial& second)
		{
			return first.Friction == second.Friction && first.Restitution == second.Restitution &&
				   first.IsTrigger == second.IsTrigger;
		}

		bool SameBox(const BoxColliderComponent& first, const BoxColliderComponent& second)
		{
			return first.HalfExtents == second.HalfExtents && first.Offset == second.Offset &&
				   SameMaterial(first, second);
		}

		bool SameSphere(const SphereColliderComponent& first, const SphereColliderComponent& second)
		{
			return first.Radius == second.Radius && first.Offset == second.Offset && SameMaterial(first, second);
		}

		bool SameCapsule(const CapsuleColliderComponent& first, const CapsuleColliderComponent& second)
		{
			return first.Radius == second.Radius && first.Height == second.Height && first.Offset == second.Offset &&
				   SameMaterial(first, second);
		}

	} // namespace

	void Scene::RememberSimulation(SimulatedBody& simulated, const TransformComponent& transform,
								   const RigidBodyComponent& rigid, const BoxColliderComponent* box,
								   const SphereColliderComponent* sphere, const CapsuleColliderComponent* capsule)
	{
		simulated.WrittenTransform = transform;
		simulated.WrittenRigid = rigid;
		simulated.HasBox = box != nullptr;
		if (box != nullptr)
			simulated.Box = *box;
		simulated.HasSphere = sphere != nullptr;
		if (sphere != nullptr)
			simulated.Sphere = *sphere;
		simulated.HasCapsule = capsule != nullptr;
		if (capsule != nullptr)
			simulated.Capsule = *capsule;
	}

	bool Scene::CollidersDiffer(const SimulatedBody& simulated, const TransformComponent& transform,
								const BoxColliderComponent* box, const SphereColliderComponent* sphere,
								const CapsuleColliderComponent* capsule) const
	{
		if (simulated.WrittenTransform.Scale != transform.Scale)
			return true;
		if (simulated.HasBox != (box != nullptr) || (box != nullptr && !SameBox(simulated.Box, *box)))
			return true;
		if (simulated.HasSphere != (sphere != nullptr) || (sphere != nullptr && !SameSphere(simulated.Sphere, *sphere)))
			return true;
		if (simulated.HasCapsule != (capsule != nullptr) ||
			(capsule != nullptr && !SameCapsule(simulated.Capsule, *capsule)))
			return true;
		return false;
	}

	struct Scene::Store
	{
		virtual ~Store() = default;
		virtual void Remove(std::uint32_t index) = 0;
		virtual bool Contains(std::uint32_t index) const = 0;
		virtual void Copy(std::uint32_t source, std::uint32_t destination) = 0;
	};

	template <typename T> struct Scene::TypedStore : Scene::Store
	{
		std::deque<std::optional<T>> Values;

		T& Set(std::uint32_t index, T value)
		{
			if (Values.size() <= index)
				Values.resize(static_cast<std::size_t>(index) + 1);
			Values[index] = std::move(value);
			return *Values[index];
		}

		T* TryGet(std::uint32_t index)
		{
			if (index >= Values.size() || !Values[index].has_value())
				return nullptr;
			return &(*Values[index]);
		}

		const T* TryGet(std::uint32_t index) const
		{
			if (index >= Values.size() || !Values[index].has_value())
				return nullptr;
			return &(*Values[index]);
		}

		void Remove(std::uint32_t index) override
		{
			if (index < Values.size())
				Values[index].reset();
		}

		bool Contains(std::uint32_t index) const override
		{
			return index < Values.size() && Values[index].has_value();
		}

		void Copy(std::uint32_t source, std::uint32_t destination) override
		{
			if (!Contains(source))
				return;
			Set(destination, *Values[source]);
		}
	};

	Scene::Scene()
	{
		m_Records.emplace_back();
		BindScriptApi();
	}

	Scene::~Scene()
	{
		// OnDestroy is for an entity leaving a live scene. Tearing the scene down cannot run it,
		// because a script could still create entities the world is about to destroy.
		for (auto& entry : m_Scripts)
		{
			if (entry.second.HostId != 0)
				m_ScriptHost.ReleaseScript(entry.second.HostId);
		}
		m_Scripts.clear();
	}

	Scene::EntityRecord* Scene::GetRecord(Entity entity)
	{
		if (entity.Index == 0 || entity.Index >= m_Records.size())
			return nullptr;

		EntityRecord& record = m_Records[entity.Index];
		if (!record.Alive || record.Generation != entity.Generation)
			return nullptr;
		return &record;
	}

	const Scene::EntityRecord* Scene::GetRecord(Entity entity) const
	{
		if (entity.Index == 0 || entity.Index >= m_Records.size())
			return nullptr;

		const EntityRecord& record = m_Records[entity.Index];
		if (!record.Alive || record.Generation != entity.Generation)
			return nullptr;
		return &record;
	}

	bool Scene::IsAlive(Entity entity) const
	{
		return GetRecord(entity) != nullptr;
	}

	bool Scene::IsPrefab(Entity entity) const
	{
		const EntityRecord* record = GetRecord(entity);
		return record != nullptr && record->Prefab;
	}

	std::string Scene::GetPrefabName(Entity entity) const
	{
		const EntityRecord* record = GetRecord(entity);
		if (record == nullptr || !record->Prefab)
			return {};
		return record->PrefabName;
	}

	Entity Scene::CreateEntity(std::string tag)
	{
		if (m_AliveCount >= MaxEntities)
		{
			NoteScriptFailure("Scene entity limit reached");
			return {};
		}

		std::uint32_t index = 0;
		if (!m_FreeIndices.empty())
		{
			index = m_FreeIndices.back();
			m_FreeIndices.pop_back();
		}
		else
		{
			m_Records.emplace_back();
			index = static_cast<std::uint32_t>(m_Records.size() - 1);
		}

		EntityRecord& record = m_Records[index];
		if (record.Generation == 0)
			record.Generation = 1;
		record.Alive = true;
		record.Prefab = false;
		record.PrefabName.clear();
		record.Tag = tag.empty() ? "Entity" : std::move(tag);
		record.Parent = {};
		record.Children.clear();
		++m_AliveCount;

		Entity entity;
		entity.Index = index;
		entity.Generation = record.Generation;
		AddComponent(entity, TransformComponent{});
		return entity;
	}

	void Scene::DestroyEntity(Entity entity)
	{
		EntityRecord* record = GetRecord(entity);
		if (record == nullptr)
			return;

		const std::uint64_t key = PackEntity(entity);
		if (!m_Destroying.insert(key).second)
			return;

		const std::vector<Entity> children = record->Children;
		for (const Entity child : children)
			DestroyEntity(child);
		record = GetRecord(entity);
		if (record != nullptr && record->Parent.IsValid())
		{
			if (EntityRecord* parent = GetRecord(record->Parent))
			{
				std::vector<Entity>& siblings = parent->Children;
				siblings.erase(std::remove(siblings.begin(), siblings.end(), entity), siblings.end());
			}
		}

		if (const ScriptComponent* script = TryGetComponent<ScriptComponent>(entity))
			EnsureScriptRuntime(entity, *script);

		const auto runtime = m_Scripts.find(key);
		if (runtime != m_Scripts.end() && runtime->second.HostId != 0 &&
			m_ScriptHost.HasFunction(runtime->second.HostId, "OnDestroy"))
			CallScript(entity, "OnDestroy", std::nullopt);

		ReleaseScriptRuntime(entity);
		DestroySimulatedBody(entity);

		record = GetRecord(entity);
		if (record == nullptr)
		{
			m_Destroying.erase(key);
			return;
		}

		if (record->Prefab)
			m_Prefabs.erase(record->PrefabName);

		for (const std::unique_ptr<Store>& store : m_Stores)
		{
			if (store != nullptr)
				store->Remove(entity.Index);
		}

		record->Alive = false;
		record->Prefab = false;
		record->Tag.clear();
		record->PrefabName.clear();
		record->Parent = {};
		record->Children.clear();
		record->Generation += 1;
		if (record->Generation == 0)
			record->Generation = 1;

		if (m_AliveCount > 0)
			--m_AliveCount;
		m_FreeIndices.push_back(entity.Index);
		m_Destroying.erase(key);
	}

	std::vector<Entity> Scene::GetEntities() const
	{
		std::vector<Entity> entities;
		entities.reserve(m_AliveCount);
		for (std::uint32_t index = 1; index < m_Records.size(); ++index)
		{
			const EntityRecord& record = m_Records[index];
			if (!record.Alive)
				continue;

			Entity entity;
			entity.Index = index;
			entity.Generation = record.Generation;
			entities.push_back(entity);
		}

		return entities;
	}

	bool Scene::Clear()
	{
		m_LastScriptError.clear();
		for (int pass = 0; pass < MaxScriptCreationsPerUpdate && m_AliveCount > 0; ++pass)
		{
			const std::vector<Entity> entities = GetEntities();
			for (Entity entity : entities)
				DestroyEntity(entity);
		}

		m_PhysicsAccumulator = 0.0f;
		SetGravity(Vector3(0.0f, -9.81f, 0.0f));
		if (m_AliveCount != 0)
		{
			NoteScriptFailure("Scene clear stopped before every entity was destroyed");
			return false;
		}

		m_Settings = {};
		m_Time = 0.0;
		m_UiCommands.clear();
		m_SoundRequests.clear();
		m_SceneRequest.reset();
		m_QuitRequested = false;
		return true;
	}

	std::string Scene::GetTag(Entity entity) const
	{
		const EntityRecord* record = GetRecord(entity);
		if (record == nullptr)
			return {};
		return record->Tag;
	}

	void Scene::SetTag(Entity entity, std::string tag)
	{
		EntityRecord* record = GetRecord(entity);
		if (record == nullptr)
			return;
		record->Tag = std::move(tag);
	}

	Entity Scene::FindEntity(std::string_view tag) const
	{
		for (std::uint32_t index = 1; index < m_Records.size(); ++index)
		{
			const EntityRecord& record = m_Records[index];
			if (!record.Alive || record.Prefab || record.Tag != tag)
				continue;

			Entity entity;
			entity.Index = index;
			entity.Generation = record.Generation;
			return entity;
		}

		return {};
	}

	bool Scene::SetParent(Entity child, Entity parent)
	{
		EntityRecord* record = GetRecord(child);
		if (record == nullptr)
			return false;
		if (parent.IsValid() && GetRecord(parent) == nullptr)
			return false;
		if (parent == child)
			return false;

		Entity cursor = parent;
		while (cursor.IsValid())
		{
			if (cursor == child)
				return false;
			const EntityRecord* parentRecord = GetRecord(cursor);
			if (parentRecord == nullptr)
				break;
			cursor = parentRecord->Parent;
		}

		if (record->Parent == parent)
			return true;

		if (record->Parent.IsValid())
		{
			if (EntityRecord* previous = GetRecord(record->Parent))
			{
				std::vector<Entity>& siblings = previous->Children;
				siblings.erase(std::remove(siblings.begin(), siblings.end(), child), siblings.end());
			}
		}

		record->Parent = parent;
		if (parent.IsValid())
			GetRecord(parent)->Children.push_back(child);
		return true;
	}

	Entity Scene::GetParent(Entity entity) const
	{
		const EntityRecord* record = GetRecord(entity);
		if (record == nullptr || !record->Parent.IsValid() || GetRecord(record->Parent) == nullptr)
			return {};
		return record->Parent;
	}

	std::vector<Entity> Scene::GetChildren(Entity entity) const
	{
		const EntityRecord* record = GetRecord(entity);
		if (record == nullptr)
			return {};
		return record->Children;
	}

	std::vector<Entity> Scene::CollectDescendants(Entity entity) const
	{
		std::vector<Entity> descendants;
		std::vector<Entity> pending = GetChildren(entity);
		while (!pending.empty())
		{
			const Entity current = pending.back();
			pending.pop_back();
			if (!IsAlive(current))
				continue;

			descendants.push_back(current);
			const std::vector<Entity> children = GetChildren(current);
			pending.insert(pending.end(), children.begin(), children.end());
		}

		return descendants;
	}

	void Scene::MoveWithChildren(Entity entity, Vector3 translation)
	{
		if (!IsAlive(entity))
			return;

		const Vector3 delta = translation - GetTranslation(entity);
		SetTranslation(entity, translation);
		if (glm::length(delta) <= 1.0e-8f)
			return;

		for (const Entity descendant : CollectDescendants(entity))
			SetTranslation(descendant, GetTranslation(descendant) + delta);
	}

	void Scene::RotateWithChildren(Entity entity, Quaternion rotation)
	{
		TransformComponent* transform = TryGetComponent<TransformComponent>(entity);
		if (transform == nullptr)
			return;

		if (glm::length(rotation) <= 1.0e-6f)
			return;
		rotation = glm::normalize(rotation);
		if (!std::isfinite(rotation.w) || !std::isfinite(rotation.x) || !std::isfinite(rotation.y) ||
			!std::isfinite(rotation.z))
			return;

		const Quaternion previous = glm::length(transform->Rotation) <= 1.0e-6f ? Quaternion(1.0f, 0.0f, 0.0f, 0.0f)
																				: glm::normalize(transform->Rotation);
		const Vector3 origin = transform->Translation;
		const Quaternion delta = glm::normalize(rotation * glm::inverse(previous));
		transform->Rotation = rotation;
		RefreshEntity(entity);
		if (!std::isfinite(glm::angle(delta)) || glm::angle(delta) <= 1.0e-5f)
			return;

		for (const Entity descendant : CollectDescendants(entity))
		{
			TransformComponent* child = TryGetComponent<TransformComponent>(descendant);
			if (child == nullptr)
				continue;

			child->Translation = origin + (delta * (child->Translation - origin));
			child->Rotation = glm::normalize(delta * child->Rotation);
			RefreshEntity(descendant);
		}
	}

	void Scene::ScaleWithChildren(Entity entity, Vector3 scale)
	{
		TransformComponent* transform = TryGetComponent<TransformComponent>(entity);
		if (transform == nullptr)
			return;
		if (!std::isfinite(scale.x) || !std::isfinite(scale.y) || !std::isfinite(scale.z))
			return;

		const Vector3 previous = transform->Scale;
		const Vector3 origin = transform->Translation;
		const Quaternion rotation = glm::length(transform->Rotation) <= 1.0e-6f ? Quaternion(1.0f, 0.0f, 0.0f, 0.0f)
																				: glm::normalize(transform->Rotation);
		const float previousAxis[3] = {previous.x, previous.y, previous.z};
		const float scaleAxis[3] = {scale.x, scale.y, scale.z};
		float ratioAxis[3] = {1.0f, 1.0f, 1.0f};
		for (int axis = 0; axis < 3; ++axis)
		{
			if (std::abs(previousAxis[axis]) <= 1.0e-6f)
				continue;
			ratioAxis[axis] = scaleAxis[axis] / previousAxis[axis];
		}
		const Vector3 ratio(ratioAxis[0], ratioAxis[1], ratioAxis[2]);

		transform->Scale = scale;
		RefreshEntity(entity);
		const bool unchanged = std::abs(ratio.x - 1.0f) <= 1.0e-5f && std::abs(ratio.y - 1.0f) <= 1.0e-5f &&
							   std::abs(ratio.z - 1.0f) <= 1.0e-5f;
		if (unchanged)
			return;

		for (const Entity descendant : CollectDescendants(entity))
		{
			TransformComponent* child = TryGetComponent<TransformComponent>(descendant);
			if (child == nullptr)
				continue;

			const Vector3 local = glm::inverse(rotation) * (child->Translation - origin);
			child->Translation = origin + (rotation * Vector3(local.x * ratio.x, local.y * ratio.y, local.z * ratio.z));
			child->Scale = Vector3(child->Scale.x * ratio.x, child->Scale.y * ratio.y, child->Scale.z * ratio.z);
			RefreshEntity(descendant);
		}
	}

	Entity Scene::CreatePrefab(std::string name)
	{
		if (name.empty())
			return {};

		if (const Entity existing = FindPrefab(name))
			return existing;

		Entity entity = CreateEntity(name);
		EntityRecord* record = GetRecord(entity);
		if (record == nullptr)
			return {};

		record->Prefab = true;
		record->PrefabName = name;
		m_Prefabs.emplace(std::move(name), entity);
		return entity;
	}

	Entity Scene::FindPrefab(std::string_view name) const
	{
		const auto found = m_Prefabs.find(std::string(name));
		if (found == m_Prefabs.end() || !IsAlive(found->second))
			return {};
		return found->second;
	}

	Entity Scene::SpawnPrefab(std::string_view name)
	{
		const Entity source = FindPrefab(name);
		if (!source)
			return {};
		return SpawnEntity(source);
	}

	Entity Scene::SpawnEntity(Entity source)
	{
		if (!IsAlive(source))
			return {};

		Entity copy = CreateEntity(GetTag(source));
		if (!copy)
			return {};

		CopyComponents(source, copy);
		RefreshEntity(copy);
		return copy;
	}

	void Scene::CopyComponents(Entity source, Entity destination)
	{
		for (const std::unique_ptr<Store>& store : m_Stores)
		{
			if (store != nullptr && store->Contains(source.Index))
				store->Copy(source.Index, destination.Index);
		}
	}

	template <typename T> Scene::TypedStore<T>& Scene::Pool()
	{
		const std::size_t index = ComponentTypeIndex<T>();
		if (m_Stores.size() <= index)
			m_Stores.resize(index + 1);
		if (m_Stores[index] == nullptr)
			m_Stores[index] = std::make_unique<TypedStore<T>>();
		return static_cast<TypedStore<T>&>(*m_Stores[index]);
	}

	template <typename T> const Scene::TypedStore<T>* Scene::FindPool() const
	{
		const std::size_t index = ComponentTypeIndex<T>();
		if (index >= m_Stores.size() || m_Stores[index] == nullptr)
			return nullptr;
		return static_cast<const TypedStore<T>*>(m_Stores[index].get());
	}

	template <typename T> T& Scene::AddComponent(Entity entity, T component)
	{
		if (!IsAlive(entity))
			Assert::Fail("Scene::AddComponent", __FILE__, __LINE__, "Entity is not alive");

		T& stored = Pool<T>().Set(entity.Index, std::move(component));
		RefreshEntity(entity);
		return stored;
	}

	template <typename T> bool Scene::HasComponent(Entity entity) const
	{
		const TypedStore<T>* store = FindPool<T>();
		return store != nullptr && store->Contains(entity.Index) && IsAlive(entity);
	}

	template <typename T> T* Scene::TryGetComponent(Entity entity)
	{
		if (!IsAlive(entity))
			return nullptr;
		return Pool<T>().TryGet(entity.Index);
	}

	template <typename T> const T* Scene::TryGetComponent(Entity entity) const
	{
		if (!IsAlive(entity))
			return nullptr;

		const TypedStore<T>* store = FindPool<T>();
		if (store == nullptr)
			return nullptr;
		return store->TryGet(entity.Index);
	}

	template <typename T> void Scene::RemoveComponent(Entity entity)
	{
		if (!IsAlive(entity))
			return;

		Pool<T>().Remove(entity.Index);
		if constexpr (std::is_same_v<T, ScriptComponent>)
			ReleaseScriptRuntime(entity);
		RefreshEntity(entity);
	}

	template <typename T, typename Function> void Scene::ForEach(Function&& function)
	{
		TypedStore<T>& store = Pool<T>();
		for (std::uint32_t index = 1; index < store.Values.size(); ++index)
		{
			if (!store.Values[index].has_value())
				continue;
			if (index >= m_Records.size() || !m_Records[index].Alive)
				continue;

			Entity entity;
			entity.Index = index;
			entity.Generation = m_Records[index].Generation;
			function(entity, *store.Values[index]);
		}
	}

	void Scene::SetTranslation(Entity entity, Vector3 translation)
	{
		TransformComponent* transform = TryGetComponent<TransformComponent>(entity);
		if (transform == nullptr)
			return;
		transform->Translation = translation;
		RefreshEntity(entity);
	}

	Vector3 Scene::GetTranslation(Entity entity) const
	{
		const TransformComponent* transform = TryGetComponent<TransformComponent>(entity);
		if (transform == nullptr)
			return Vector3(0.0f);
		return transform->Translation;
	}

	void Scene::SetRotationEuler(Entity entity, Vector3 eulerRadians)
	{
		TransformComponent* transform = TryGetComponent<TransformComponent>(entity);
		if (transform == nullptr)
			return;
		transform->SetEulerRadians(eulerRadians);
		RefreshEntity(entity);
	}

	Vector3 Scene::GetRotationEuler(Entity entity) const
	{
		const TransformComponent* transform = TryGetComponent<TransformComponent>(entity);
		if (transform == nullptr)
			return Vector3(0.0f);
		return transform->GetEulerRadians();
	}

	void Scene::SetScale(Entity entity, Vector3 scale)
	{
		TransformComponent* transform = TryGetComponent<TransformComponent>(entity);
		if (transform == nullptr)
			return;
		transform->Scale = scale;
		RefreshEntity(entity);
	}

	Vector3 Scene::GetScale(Entity entity) const
	{
		const TransformComponent* transform = TryGetComponent<TransformComponent>(entity);
		if (transform == nullptr)
			return Vector3(1.0f);
		return transform->Scale;
	}

	void Scene::AddRigidBody(Entity entity, BodyType type)
	{
		if (!IsAlive(entity))
			return;

		if (RigidBodyComponent* body = TryGetComponent<RigidBodyComponent>(entity))
		{
			body->Type = type;
			RefreshEntity(entity);
			return;
		}

		RigidBodyComponent body;
		body.Type = type;
		AddComponent(entity, body);
	}

	void Scene::SetBodyType(Entity entity, BodyType type)
	{
		RigidBodyComponent* body = TryGetComponent<RigidBodyComponent>(entity);
		if (body == nullptr)
			return;
		body->Type = type;
		RefreshEntity(entity);
	}

	BodyType Scene::GetBodyType(Entity entity) const
	{
		const RigidBodyComponent* body = TryGetComponent<RigidBodyComponent>(entity);
		if (body == nullptr)
			return BodyType::Dynamic;
		return body->Type;
	}

	void Scene::SetMass(Entity entity, float mass)
	{
		RigidBodyComponent* body = TryGetComponent<RigidBodyComponent>(entity);
		if (body == nullptr)
			return;
		body->Mass = mass;
		RefreshEntity(entity);
	}

	float Scene::GetMass(Entity entity) const
	{
		const RigidBodyComponent* body = TryGetComponent<RigidBodyComponent>(entity);
		if (body == nullptr)
			return 0.0f;
		return body->Mass;
	}

	void Scene::SetLinearDamping(Entity entity, float damping)
	{
		RigidBodyComponent* body = TryGetComponent<RigidBodyComponent>(entity);
		if (body == nullptr)
			return;
		body->LinearDamping = damping;
		RefreshEntity(entity);
	}

	void Scene::SetAngularDamping(Entity entity, float damping)
	{
		RigidBodyComponent* body = TryGetComponent<RigidBodyComponent>(entity);
		if (body == nullptr)
			return;
		body->AngularDamping = damping;
		RefreshEntity(entity);
	}

	void Scene::SetGravityEnabled(Entity entity, bool enabled)
	{
		RigidBodyComponent* body = TryGetComponent<RigidBodyComponent>(entity);
		if (body == nullptr)
			return;
		body->GravityEnabled = enabled;
		RefreshEntity(entity);
	}

	void Scene::SetRotationLocked(Entity entity, bool locked)
	{
		RigidBodyComponent* body = TryGetComponent<RigidBodyComponent>(entity);
		if (body == nullptr)
			return;
		body->RotationLocked = locked;
		RefreshEntity(entity);
	}

	void Scene::SetLinearVelocity(Entity entity, Vector3 velocity)
	{
		RigidBodyComponent* body = TryGetComponent<RigidBodyComponent>(entity);
		if (body == nullptr)
			return;
		body->LinearVelocity = velocity;
		RefreshEntity(entity);
	}

	Vector3 Scene::GetLinearVelocity(Entity entity) const
	{
		const RigidBodyComponent* body = TryGetComponent<RigidBodyComponent>(entity);
		if (body == nullptr)
			return Vector3(0.0f);
		return body->LinearVelocity;
	}

	void Scene::SetAngularVelocity(Entity entity, Vector3 velocity)
	{
		RigidBodyComponent* body = TryGetComponent<RigidBodyComponent>(entity);
		if (body == nullptr)
			return;
		body->AngularVelocity = velocity;
		RefreshEntity(entity);
	}

	Vector3 Scene::GetAngularVelocity(Entity entity) const
	{
		const RigidBodyComponent* body = TryGetComponent<RigidBodyComponent>(entity);
		if (body == nullptr)
			return Vector3(0.0f);
		return body->AngularVelocity;
	}

	void Scene::AddForce(Entity entity, Vector3 force)
	{
		RefreshEntity(entity);
		const auto found = m_Simulated.find(PackEntity(entity));
		if (found == m_Simulated.end())
			return;
		found->second.PendingForce += force;
	}

	void Scene::AddImpulse(Entity entity, Vector3 impulse)
	{
		RefreshEntity(entity);
		const auto found = m_Simulated.find(PackEntity(entity));
		if (found == m_Simulated.end() || !found->second.Body)
			return;

		m_Physics.AddImpulse(found->second.Body, impulse);
		if (RigidBodyComponent* rigid = TryGetComponent<RigidBodyComponent>(entity))
		{
			rigid->LinearVelocity = m_Physics.GetLinearVelocity(found->second.Body);
			found->second.WrittenRigid.LinearVelocity = rigid->LinearVelocity;
		}
	}

	void Scene::SetBoxCollider(Entity entity, BoxColliderComponent collider)
	{
		if (!IsAlive(entity))
			return;
		AddComponent(entity, std::move(collider));
	}

	void Scene::SetSphereCollider(Entity entity, SphereColliderComponent collider)
	{
		if (!IsAlive(entity))
			return;
		AddComponent(entity, std::move(collider));
	}

	void Scene::SetCapsuleCollider(Entity entity, CapsuleColliderComponent collider)
	{
		if (!IsAlive(entity))
			return;
		AddComponent(entity, std::move(collider));
	}

	void Scene::SetScript(Entity entity, std::string source)
	{
		if (!IsAlive(entity))
			return;

		if (source.empty())
		{
			RemoveComponent<ScriptComponent>(entity);
			return;
		}

		ScriptComponent script;
		script.Source = std::move(source);
		AddComponent(entity, std::move(script));
	}

	bool Scene::AreColliding(Entity first, Entity second)
	{
		const auto firstBody = m_Simulated.find(PackEntity(first));
		const auto secondBody = m_Simulated.find(PackEntity(second));
		if (firstBody == m_Simulated.end() || secondBody == m_Simulated.end())
			return false;
		return m_Physics.AreOverlapping(firstBody->second.Body, secondBody->second.Body);
	}

	bool Scene::IsTriggerOverlapping(Entity first, Entity second) const
	{
		const auto firstBody = m_Simulated.find(PackEntity(first));
		const auto secondBody = m_Simulated.find(PackEntity(second));
		if (firstBody == m_Simulated.end() || secondBody == m_Simulated.end())
			return false;
		return m_Physics.IsTriggerOverlapping(firstBody->second.Body, secondBody->second.Body);
	}

	std::optional<RaycastHit> Scene::Raycast(Vector3 origin, Vector3 direction, float maxDistance) const
	{
		const std::optional<PhysicsRaycastHit> hit = m_Physics.Raycast(origin, direction, maxDistance);
		if (!hit.has_value())
			return std::nullopt;

		const auto found = m_EntityByBody.find(hit->Body.GetKey());
		if (found == m_EntityByBody.end() || !IsAlive(found->second))
			return std::nullopt;

		RaycastHit result;
		result.Target = found->second;
		result.Point = hit->Point;
		result.Normal = hit->Normal;
		result.Distance = hit->Distance;
		return result;
	}

	void Scene::SetGravity(Vector3 gravity)
	{
		m_Physics.SetGravity(gravity);
	}

	Vector3 Scene::GetGravity() const
	{
		return m_Physics.GetGravity();
	}

	void Scene::SetSettings(const SceneSettings& settings)
	{
		m_Settings = settings;
	}

	const InputState& Scene::GetInput() const
	{
		static const InputState s_NoInput;
		return m_Input != nullptr ? *m_Input : s_NoInput;
	}

	void Scene::DrawUi(UiCommand command)
	{
		// A script that draws in a loop without bound would otherwise grow this every frame.
		constexpr std::size_t MaxUiCommands = 4096;
		if (m_UiCommands.size() < MaxUiCommands)
			m_UiCommands.push_back(std::move(command));
	}

	void Scene::RequestSound(SoundRequest request)
	{
		constexpr std::size_t MaxSoundRequests = 256;
		if (m_SoundRequests.size() < MaxSoundRequests)
			m_SoundRequests.push_back(std::move(request));
	}

	std::vector<SoundRequest> Scene::TakeSoundRequests()
	{
		std::vector<SoundRequest> requests;
		requests.swap(m_SoundRequests);
		return requests;
	}

	std::optional<std::string> Scene::TakeSceneRequest()
	{
		std::optional<std::string> request;
		request.swap(m_SceneRequest);
		return request;
	}

	void Scene::OnUpdate(Timestep timestep)
	{
		m_LastScriptError.clear();
		m_UiCommands.clear();
		const float seconds = std::max(timestep.GetSeconds(), 0.0f);
		m_Time += seconds;
		RunCreates();
		RunUpdates(seconds);
		RunCreates();
		for (auto& entry : m_Scripts)
		{
			if (entry.second.Created && !entry.second.Halted)
				entry.second.CanUpdate = true;
		}
		Simulate(seconds);
	}

	void Scene::NoteScriptFailure(std::string_view message)
	{
		if (message.empty())
			return;
		m_LastScriptError.assign(message.begin(), message.end());
		TN_CORE_ERROR("{}", m_LastScriptError);
	}

	void Scene::DestroySimulatedBody(Entity entity)
	{
		const auto found = m_Simulated.find(PackEntity(entity));
		if (found == m_Simulated.end())
			return;

		if (found->second.Body)
			m_EntityByBody.erase(found->second.Body.GetKey());
		m_Physics.DestroyBody(found->second.Body);
		m_Simulated.erase(found);
	}

	void Scene::RefreshEntity(Entity entity)
	{
		if (!IsAlive(entity) || IsPrefab(entity))
		{
			DestroySimulatedBody(entity);
			return;
		}

		RigidBodyComponent* rigid = TryGetComponent<RigidBodyComponent>(entity);
		TransformComponent* transform = TryGetComponent<TransformComponent>(entity);
		if (rigid == nullptr || transform == nullptr)
		{
			DestroySimulatedBody(entity);
			return;
		}

		const BoxColliderComponent* box = TryGetComponent<BoxColliderComponent>(entity);
		const SphereColliderComponent* sphere = TryGetComponent<SphereColliderComponent>(entity);
		const CapsuleColliderComponent* capsule = TryGetComponent<CapsuleColliderComponent>(entity);
		SimulatedBody& simulated = m_Simulated[PackEntity(entity)];

		if (!simulated.Body)
		{
			simulated.Body = m_Physics.CreateBody(*transform, *rigid);
			if (!simulated.Body)
			{
				m_Simulated.erase(PackEntity(entity));
				return;
			}

			m_EntityByBody[simulated.Body.GetKey()] = entity;
			m_Physics.SetColliders(simulated.Body, box, sphere, capsule, transform->Scale);
			rigid->LinearVelocity = m_Physics.GetLinearVelocity(simulated.Body);
			rigid->AngularVelocity = m_Physics.GetAngularVelocity(simulated.Body);
			RememberSimulation(simulated, *transform, *rigid, box, sphere, capsule);
			return;
		}

		const bool linearAuthored = rigid->LinearVelocity != simulated.WrittenRigid.LinearVelocity;
		const bool angularAuthored = rigid->AngularVelocity != simulated.WrittenRigid.AngularVelocity;
		const bool settingsDiffer = BodySettingsDiffer(simulated.WrittenRigid, *rigid);
		const bool collidersDiffer = CollidersDiffer(simulated, *transform, box, sphere, capsule);
		const bool transformDiffer = simulated.WrittenTransform.Translation != transform->Translation ||
									 simulated.WrittenTransform.Rotation != transform->Rotation;

		if (settingsDiffer)
			m_Physics.ApplyBody(simulated.Body, *rigid);
		if (collidersDiffer)
			m_Physics.SetColliders(simulated.Body, box, sphere, capsule, transform->Scale);
		if (transformDiffer)
			m_Physics.SetTransform(simulated.Body, *transform);

		if (linearAuthored)
			m_Physics.SetLinearVelocity(simulated.Body, rigid->LinearVelocity);
		else if (collidersDiffer || settingsDiffer)
			rigid->LinearVelocity = m_Physics.GetLinearVelocity(simulated.Body);

		if (angularAuthored)
			m_Physics.SetAngularVelocity(simulated.Body, rigid->AngularVelocity);
		else if (collidersDiffer || settingsDiffer)
			rigid->AngularVelocity = m_Physics.GetAngularVelocity(simulated.Body);

		RememberSimulation(simulated, *transform, *rigid, box, sphere, capsule);
	}

	void Scene::WriteBackSimulation()
	{
		for (auto& entry : m_Simulated)
		{
			SimulatedBody& simulated = entry.second;
			if (!simulated.Body)
				continue;

			const Entity entity = UnpackEntity(entry.first);
			TransformComponent* transform = TryGetComponent<TransformComponent>(entity);
			RigidBodyComponent* rigid = TryGetComponent<RigidBodyComponent>(entity);
			if (transform == nullptr || rigid == nullptr)
				continue;

			const Vector3 scale = transform->Scale;
			const TransformComponent physical = m_Physics.GetTransform(simulated.Body);
			transform->Translation = physical.Translation;
			transform->Rotation = physical.Rotation;
			transform->Scale = scale;
			rigid->LinearVelocity = m_Physics.GetLinearVelocity(simulated.Body);
			rigid->AngularVelocity = m_Physics.GetAngularVelocity(simulated.Body);
			simulated.WrittenTransform = *transform;
			simulated.WrittenRigid = *rigid;
		}
	}

	void Scene::Simulate(float seconds)
	{
		std::vector<Entity> rigidEntities;
		ForEach<RigidBodyComponent>([&](Entity entity, RigidBodyComponent&) { rigidEntities.push_back(entity); });
		for (Entity entity : rigidEntities)
			RefreshEntity(entity);

		const float step = PhysicsStepSeconds;
		const float maxAccumulated = step * static_cast<float>(MaxPhysicsStepsPerFrame);
		m_PhysicsAccumulator = std::min(m_PhysicsAccumulator + std::max(seconds, 0.0f), maxAccumulated);

		int steps = 0;
		while (m_PhysicsAccumulator >= step && steps < MaxPhysicsStepsPerFrame)
		{
			for (auto& entry : m_Simulated)
			{
				if (entry.second.Body && entry.second.PendingForce != Vector3(0.0f))
					m_Physics.AddForce(entry.second.Body, entry.second.PendingForce);
			}

			m_Physics.Step(step);
			WriteBackSimulation();
			m_PhysicsAccumulator -= step;
			++steps;
		}

		for (auto& entry : m_Simulated)
			entry.second.PendingForce = Vector3(0.0f);
	}

	void Scene::ReleaseScriptRuntime(Entity entity)
	{
		const auto found = m_Scripts.find(PackEntity(entity));
		if (found == m_Scripts.end())
			return;
		if (found->second.HostId != 0)
			m_ScriptHost.ReleaseScript(found->second.HostId);
		m_Scripts.erase(found);
	}

	bool Scene::EnsureScriptRuntime(Entity entity, const ScriptComponent& script)
	{
		const std::uint64_t key = PackEntity(entity);
		if (script.Source.empty())
		{
			ReleaseScriptRuntime(entity);
			return false;
		}

		ScriptRuntime& runtime = m_Scripts[key];
		if (runtime.Failed && runtime.Source == script.Source && runtime.HostId == 0)
			return false;
		if (runtime.HostId != 0 && runtime.Source == script.Source)
			return true;

		if (runtime.HostId != 0)
			m_ScriptHost.ReleaseScript(runtime.HostId);

		const std::string source = script.Source;
		runtime = {};
		runtime.Source = source;
		const std::string name = script.Name.empty() ? GetTag(entity) : script.Name;
		const std::optional<std::uint64_t> loaded = m_ScriptHost.LoadScript(source, name);
		if (!loaded.has_value())
		{
			runtime.Failed = true;
			runtime.Source = source;
			NoteScriptFailure(m_ScriptHost.GetLastError());
			return false;
		}

		runtime.HostId = *loaded;
		runtime.Created = false;
		runtime.Failed = false;
		return true;
	}

	bool Scene::CallScript(Entity entity, std::string_view function, std::optional<double> argument)
	{
		const auto found = m_Scripts.find(PackEntity(entity));
		if (found == m_Scripts.end() || found->second.HostId == 0)
			return true;

		m_ScriptHost.SetInteger(found->second.HostId, "entity", static_cast<std::int64_t>(PackEntity(entity)));
		const bool ok = argument.has_value() ? m_ScriptHost.Call(found->second.HostId, function, *argument)
											 : m_ScriptHost.Call(found->second.HostId, function);
		if (!ok)
		{
			// A failing OnUpdate would report the same error every frame. Stop that script's updates;
			// the entity keeps running physics and the rest of the scene keeps playing.
			if (function == "OnUpdate")
			{
				found->second.CanUpdate = false;
				found->second.Halted = true;
				NoteScriptFailure(m_ScriptHost.GetLastError() + "\n" + GetTag(entity) +
								  ": OnUpdate stopped after this error");
			}
			else
				NoteScriptFailure(m_ScriptHost.GetLastError());
		}
		return ok;
	}

	void Scene::RunCreates()
	{
		for (int pass = 0; pass < MaxScriptCreationsPerUpdate; ++pass)
		{
			std::vector<Entity> pending;
			ForEach<ScriptComponent>(
				[&](Entity entity, ScriptComponent& script)
				{
					if (IsPrefab(entity))
						return;
					if (!EnsureScriptRuntime(entity, script))
						return;

					const auto found = m_Scripts.find(PackEntity(entity));
					if (found != m_Scripts.end() && found->second.HostId != 0 && !found->second.Created)
						pending.push_back(entity);
				});

			if (pending.empty())
				return;

			for (Entity entity : pending)
			{
				if (!IsAlive(entity) || IsPrefab(entity))
					continue;

				CallScript(entity, "OnCreate", std::nullopt);
				const auto found = m_Scripts.find(PackEntity(entity));
				if (found != m_Scripts.end())
					found->second.Created = true;
			}
		}

		bool unfinished = false;
		ForEach<ScriptComponent>(
			[&](Entity entity, ScriptComponent& script)
			{
				if (IsPrefab(entity) || !EnsureScriptRuntime(entity, script))
					return;
				const auto found = m_Scripts.find(PackEntity(entity));
				if (found != m_Scripts.end() && found->second.HostId != 0 && !found->second.Created)
					unfinished = true;
			});

		if (unfinished && m_LastScriptError.find("Script creation stopped") == std::string::npos)
			NoteScriptFailure("Script creation stopped after 1024 creation passes in one update");
	}

	void Scene::RunUpdates(float seconds)
	{
		std::vector<Entity> updating;
		ForEach<ScriptComponent>(
			[&](Entity entity, ScriptComponent& script)
			{
				if (IsPrefab(entity))
					return;
				if (!EnsureScriptRuntime(entity, script))
					return;

				const auto found = m_Scripts.find(PackEntity(entity));
				if (found != m_Scripts.end() && found->second.CanUpdate)
					updating.push_back(entity);
			});

		for (Entity entity : updating)
		{
			if (!IsAlive(entity))
				continue;

			const auto found = m_Scripts.find(PackEntity(entity));
			if (found == m_Scripts.end() || !found->second.CanUpdate)
				continue;
			CallScript(entity, "OnUpdate", seconds);
		}
	}

	template TransformComponent& Scene::AddComponent(Entity, TransformComponent);
	template bool Scene::HasComponent<TransformComponent>(Entity) const;
	template TransformComponent* Scene::TryGetComponent(Entity);
	template const TransformComponent* Scene::TryGetComponent(Entity) const;
	template void Scene::RemoveComponent<TransformComponent>(Entity);

	template RigidBodyComponent& Scene::AddComponent(Entity, RigidBodyComponent);
	template bool Scene::HasComponent<RigidBodyComponent>(Entity) const;
	template RigidBodyComponent* Scene::TryGetComponent(Entity);
	template const RigidBodyComponent* Scene::TryGetComponent(Entity) const;
	template void Scene::RemoveComponent<RigidBodyComponent>(Entity);

	template BoxColliderComponent& Scene::AddComponent(Entity, BoxColliderComponent);
	template bool Scene::HasComponent<BoxColliderComponent>(Entity) const;
	template BoxColliderComponent* Scene::TryGetComponent(Entity);
	template const BoxColliderComponent* Scene::TryGetComponent(Entity) const;
	template void Scene::RemoveComponent<BoxColliderComponent>(Entity);

	template SphereColliderComponent& Scene::AddComponent(Entity, SphereColliderComponent);
	template bool Scene::HasComponent<SphereColliderComponent>(Entity) const;
	template SphereColliderComponent* Scene::TryGetComponent(Entity);
	template const SphereColliderComponent* Scene::TryGetComponent(Entity) const;
	template void Scene::RemoveComponent<SphereColliderComponent>(Entity);

	template CapsuleColliderComponent& Scene::AddComponent(Entity, CapsuleColliderComponent);
	template bool Scene::HasComponent<CapsuleColliderComponent>(Entity) const;
	template CapsuleColliderComponent* Scene::TryGetComponent(Entity);
	template const CapsuleColliderComponent* Scene::TryGetComponent(Entity) const;
	template void Scene::RemoveComponent<CapsuleColliderComponent>(Entity);

	template ScriptComponent& Scene::AddComponent(Entity, ScriptComponent);
	template bool Scene::HasComponent<ScriptComponent>(Entity) const;
	template ScriptComponent* Scene::TryGetComponent(Entity);
	template const ScriptComponent* Scene::TryGetComponent(Entity) const;
	template void Scene::RemoveComponent<ScriptComponent>(Entity);

	template PrimitiveComponent& Scene::AddComponent(Entity, PrimitiveComponent);
	template bool Scene::HasComponent<PrimitiveComponent>(Entity) const;
	template PrimitiveComponent* Scene::TryGetComponent(Entity);
	template const PrimitiveComponent* Scene::TryGetComponent(Entity) const;
	template void Scene::RemoveComponent<PrimitiveComponent>(Entity);

	template MeshComponent& Scene::AddComponent(Entity, MeshComponent);
	template bool Scene::HasComponent<MeshComponent>(Entity) const;
	template MeshComponent* Scene::TryGetComponent(Entity);
	template const MeshComponent* Scene::TryGetComponent(Entity) const;
	template void Scene::RemoveComponent<MeshComponent>(Entity);

	template CameraComponent& Scene::AddComponent(Entity, CameraComponent);
	template bool Scene::HasComponent<CameraComponent>(Entity) const;
	template CameraComponent* Scene::TryGetComponent(Entity);
	template const CameraComponent* Scene::TryGetComponent(Entity) const;
	template void Scene::RemoveComponent<CameraComponent>(Entity);

	template DirectionalLightComponent& Scene::AddComponent(Entity, DirectionalLightComponent);
	template bool Scene::HasComponent<DirectionalLightComponent>(Entity) const;
	template DirectionalLightComponent* Scene::TryGetComponent(Entity);
	template const DirectionalLightComponent* Scene::TryGetComponent(Entity) const;
	template void Scene::RemoveComponent<DirectionalLightComponent>(Entity);

	template MaterialComponent& Scene::AddComponent(Entity, MaterialComponent);
	template bool Scene::HasComponent<MaterialComponent>(Entity) const;
	template MaterialComponent* Scene::TryGetComponent(Entity);
	template const MaterialComponent* Scene::TryGetComponent(Entity) const;
	template void Scene::RemoveComponent<MaterialComponent>(Entity);

	template PointLightComponent& Scene::AddComponent(Entity, PointLightComponent);
	template bool Scene::HasComponent<PointLightComponent>(Entity) const;
	template PointLightComponent* Scene::TryGetComponent(Entity);
	template const PointLightComponent* Scene::TryGetComponent(Entity) const;
	template void Scene::RemoveComponent<PointLightComponent>(Entity);

	template SpotLightComponent& Scene::AddComponent(Entity, SpotLightComponent);
	template bool Scene::HasComponent<SpotLightComponent>(Entity) const;
	template SpotLightComponent* Scene::TryGetComponent(Entity);
	template const SpotLightComponent* Scene::TryGetComponent(Entity) const;
	template void Scene::RemoveComponent<SpotLightComponent>(Entity);

	template SoundComponent& Scene::AddComponent(Entity, SoundComponent);
	template bool Scene::HasComponent<SoundComponent>(Entity) const;
	template SoundComponent* Scene::TryGetComponent(Entity);
	template const SoundComponent* Scene::TryGetComponent(Entity) const;
	template void Scene::RemoveComponent<SoundComponent>(Entity);

} // namespace Tension
