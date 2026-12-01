#pragma once

#include "Tension/Core/Input.h"
#include "Tension/Core/Timestep.h"
#include "Tension/Physics/PhysicsWorld.h"
#include "Tension/Scene/Components.h"
#include "Tension/Scene/Entity.h"
#include "Tension/Scripting/ScriptHost.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace Tension
{

	struct RaycastHit
	{
		Entity Target;
		Vector3 Point{0.0f};
		Vector3 Normal{0.0f, 1.0f, 0.0f};
		float Distance = 0.0f;
	};

	enum class ToneMapping : std::uint8_t
	{
		Aces = 0,
		AgX,
		None
	};

	// Scene-wide environment, shadow, and post-processing settings. Saved with the scene.
	struct SceneSettings
	{
		// A Radiance HDR (.hdr) path relative to the scene file. Empty uses the procedural sky,
		// which follows the scene's directional light.
		std::string Environment;
		// Scales image-based light and the visible sky.
		float EnvironmentIntensity = 1.0f;
		// Rotation of the environment around +Y, in radians.
		float EnvironmentRotation = 0.0f;
		bool ShowSky = true;
		// Linear RGB drawn behind the scene when the sky is hidden.
		Vector3 BackgroundColor{0.1f, 0.1f, 0.12f};

		bool Shadows = true;
		float ShadowDistance = 80.0f;
		// Shadow filter radius in shadow-map texels.
		float ShadowSoftness = 2.0f;

		// Scales the linear HDR color before tonemapping.
		float Exposure = 1.0f;
		ToneMapping Tonemap = ToneMapping::Aces;
		bool Bloom = true;
		float BloomStrength = 0.04f;
		bool AmbientOcclusion = true;
		float AmbientOcclusionRadius = 0.5f;
		float AmbientOcclusionIntensity = 1.5f;
		bool AntiAliasing = true;
		float Vignette = 0.15f;
	};

	// One element of the in-game interface a script drew this frame. Positions are pixels from the
	// top-left of the game view. Colors are display (sRGB) RGBA in [0, 1].
	struct UiCommand
	{
		enum class Kind : std::uint8_t
		{
			Text,
			Rect
		};

		Kind Type = Kind::Text;
		std::string Text;
		Vector2 Position{0.0f};
		Vector2 Size{0.0f};
		float FontSize = 24.0f;
		Vector4 Color{1.0f};
		// Text alignment relative to Position: 0 left, 0.5 centered, 1 right.
		float Align = 0.0f;
	};

	// A sound a script started. Path is relative to the scene file.
	struct SoundRequest
	{
		std::string Path;
		float Volume = 1.0f;
		bool Loop = false;
	};

	// Entities, components, prefabs, scripts, and the rigid-body simulation.
	// OnUpdate runs OnCreate for scripts that have not started, OnUpdate for scripts that started
	// on an earlier update, then OnCreate for entities spawned by that pass, then the physics step.
	// A script does not receive OnUpdate on the same update that runs its OnCreate.
	// OnDestroy runs when the entity is destroyed. Scene destruction releases scripts without calling them.
	class Scene
	{
	public:
		static constexpr float PhysicsStepSeconds = PhysicsWorld::StepSeconds;
		static constexpr int MaxPhysicsStepsPerFrame = 8;
		static constexpr int MaxScriptCreationsPerUpdate = 1024;
		static constexpr std::size_t MaxEntities = 100000;

		Scene();
		~Scene();

		Scene(const Scene&) = delete;
		Scene& operator=(const Scene&) = delete;
		Scene(Scene&&) = delete;
		Scene& operator=(Scene&&) = delete;

		Entity CreateEntity(std::string tag = "Entity");
		void DestroyEntity(Entity entity);
		bool IsAlive(Entity entity) const;
		std::size_t GetEntityCount() const
		{
			return m_AliveCount;
		}

		// Live entities and prefabs, in index order.
		std::vector<Entity> GetEntities() const;

		// Destroys every entity, running OnDestroy, and restores gravity to (0, -9.81, 0).
		// Returns false when a script keeps creating entities until the creation cap.
		bool Clear();

		std::string GetTag(Entity entity) const;
		void SetTag(Entity entity, std::string tag);
		Entity FindEntity(std::string_view tag) const;

		// Parent links are authoring structure. An invalid parent means the entity is a root.
		// SetParent rejects a missing entity and a cycle. Destroying an entity destroys its children.
		// MoveWithChildren, RotateWithChildren, and ScaleWithChildren keep descendants attached.
		// Scale uses the ratio of the new scale to the previous scale in the entity's local axes.
		// An axis whose previous scale is zero does not move descendants on that axis.
		// SetTranslation, SetRotationEuler, and SetScale write one entity, so a physics step stays on that body.
		bool SetParent(Entity child, Entity parent);
		Entity GetParent(Entity entity) const;
		std::vector<Entity> GetChildren(Entity entity) const;
		void MoveWithChildren(Entity entity, Vector3 translation);
		void RotateWithChildren(Entity entity, Quaternion rotation);
		void ScaleWithChildren(Entity entity, Vector3 scale);

		// A prefab stays in the scene so its components can be edited, and it is not simulated.
		Entity CreatePrefab(std::string name);
		Entity FindPrefab(std::string_view name) const;
		bool IsPrefab(Entity entity) const;
		std::string GetPrefabName(Entity entity) const;
		Entity SpawnPrefab(std::string_view name);
		Entity SpawnEntity(Entity source);

		template <typename T> T& AddComponent(Entity entity, T component = {});
		template <typename T> bool HasComponent(Entity entity) const;
		template <typename T> T* TryGetComponent(Entity entity);
		template <typename T> const T* TryGetComponent(Entity entity) const;
		template <typename T> void RemoveComponent(Entity entity);

		void SetTranslation(Entity entity, Vector3 translation);
		Vector3 GetTranslation(Entity entity) const;
		void SetRotationEuler(Entity entity, Vector3 eulerRadians);
		Vector3 GetRotationEuler(Entity entity) const;
		void SetScale(Entity entity, Vector3 scale);
		Vector3 GetScale(Entity entity) const;

		void AddRigidBody(Entity entity, BodyType type);
		void SetBodyType(Entity entity, BodyType type);
		BodyType GetBodyType(Entity entity) const;
		void SetMass(Entity entity, float mass);
		float GetMass(Entity entity) const;
		void SetLinearDamping(Entity entity, float damping);
		void SetAngularDamping(Entity entity, float damping);
		void SetGravityEnabled(Entity entity, bool enabled);
		void SetRotationLocked(Entity entity, bool locked);

		void SetLinearVelocity(Entity entity, Vector3 velocity);
		Vector3 GetLinearVelocity(Entity entity) const;
		void SetAngularVelocity(Entity entity, Vector3 velocity);
		Vector3 GetAngularVelocity(Entity entity) const;
		void AddForce(Entity entity, Vector3 force);
		void AddImpulse(Entity entity, Vector3 impulse);

		void SetBoxCollider(Entity entity, BoxColliderComponent collider);
		void SetSphereCollider(Entity entity, SphereColliderComponent collider);
		void SetCapsuleCollider(Entity entity, CapsuleColliderComponent collider);

		void SetScript(Entity entity, std::string source);

		bool AreColliding(Entity first, Entity second);
		bool IsTriggerOverlapping(Entity first, Entity second) const;
		std::optional<RaycastHit> Raycast(Vector3 origin, Vector3 direction, float maxDistance) const;

		void SetGravity(Vector3 gravity);
		Vector3 GetGravity() const;

		void SetSettings(const SceneSettings& settings);
		const SceneSettings& GetSettings() const
		{
			return m_Settings;
		}

		// Runs scripts and physics for one frame. UI commands from the previous frame are cleared first.
		void OnUpdate(Timestep timestep);

		// Host services for scripts. The host sets the input and view size before OnUpdate and reads
		// the UI, sound, quit, and scene requests after it. A scene without input reads every key as up.
		void SetInput(const InputState* input)
		{
			m_Input = input;
		}
		const InputState& GetInput() const;
		void SetViewSize(Vector2 size)
		{
			m_ViewSize = size;
		}
		Vector2 GetViewSize() const
		{
			return m_ViewSize;
		}
		// Seconds of OnUpdate since the scene was created or cleared.
		double GetTime() const
		{
			return m_Time;
		}
		const std::vector<UiCommand>& GetUiCommands() const
		{
			return m_UiCommands;
		}
		void DrawUi(UiCommand command);
		void RequestSound(SoundRequest request);
		std::vector<SoundRequest> TakeSoundRequests();
		void RequestQuit()
		{
			m_QuitRequested = true;
		}
		bool IsQuitRequested() const
		{
			return m_QuitRequested;
		}
		// A script asked to load another scene file, relative to the current scene.
		void RequestScene(std::string path)
		{
			m_SceneRequest = std::move(path);
		}
		std::optional<std::string> TakeSceneRequest();

		const std::string& GetLastScriptError() const
		{
			return m_LastScriptError;
		}

	private:
		struct Store;
		struct EntityRecord
		{
			std::uint32_t Generation = 1;
			bool Alive = false;
			bool Prefab = false;
			std::string Tag;
			std::string PrefabName;
			Entity Parent{};
			std::vector<Entity> Children;
		};
		struct ScriptRuntime
		{
			std::uint64_t HostId = 0;
			std::string Source;
			bool Created = false;
			bool CanUpdate = false;
			bool Failed = false;
			bool Halted = false;
		};
		struct SimulatedBody
		{
			PhysicsBody Body;
			TransformComponent WrittenTransform;
			RigidBodyComponent WrittenRigid;
			bool HasBox = false;
			BoxColliderComponent Box{};
			bool HasSphere = false;
			SphereColliderComponent Sphere{};
			bool HasCapsule = false;
			CapsuleColliderComponent Capsule{};
			Vector3 PendingForce{0.0f};
		};

		template <typename T> struct TypedStore;

		void BindScriptApi();
		void NoteScriptFailure(std::string_view message);
		void RefreshEntity(Entity entity);
		void DestroySimulatedBody(Entity entity);
		void WriteBackSimulation();
		void RunCreates();
		void RunUpdates(float seconds);
		void Simulate(float seconds);
		void CopyComponents(Entity source, Entity destination);
		void ReleaseScriptRuntime(Entity entity);
		bool EnsureScriptRuntime(Entity entity, const ScriptComponent& script);
		bool CallScript(Entity entity, std::string_view function, std::optional<double> argument);

		EntityRecord* GetRecord(Entity entity);
		const EntityRecord* GetRecord(Entity entity) const;
		std::vector<Entity> CollectDescendants(Entity entity) const;

		template <typename T> TypedStore<T>& Pool();
		template <typename T> const TypedStore<T>* FindPool() const;
		template <typename T, typename Function> void ForEach(Function&& function);
		void RememberSimulation(SimulatedBody& simulated, const TransformComponent& transform,
								const RigidBodyComponent& rigid, const BoxColliderComponent* box,
								const SphereColliderComponent* sphere, const CapsuleColliderComponent* capsule);
		bool CollidersDiffer(const SimulatedBody& simulated, const TransformComponent& transform,
							 const BoxColliderComponent* box, const SphereColliderComponent* sphere,
							 const CapsuleColliderComponent* capsule) const;

		std::vector<EntityRecord> m_Records;
		std::vector<std::uint32_t> m_FreeIndices;
		std::size_t m_AliveCount = 0;
		std::vector<std::unique_ptr<Store>> m_Stores;
		std::unordered_map<std::string, Entity> m_Prefabs;
		std::unordered_map<std::uint64_t, ScriptRuntime> m_Scripts;
		std::unordered_map<std::uint64_t, SimulatedBody> m_Simulated;
		std::unordered_map<std::uint64_t, Entity> m_EntityByBody;
		std::unordered_set<std::uint64_t> m_Destroying;

		ScriptHost m_ScriptHost;
		PhysicsWorld m_Physics;
		float m_PhysicsAccumulator = 0.0f;
		std::string m_LastScriptError;
		SceneSettings m_Settings;
		const InputState* m_Input = nullptr;
		Vector2 m_ViewSize{1280.0f, 720.0f};
		double m_Time = 0.0;
		std::vector<UiCommand> m_UiCommands;
		std::vector<SoundRequest> m_SoundRequests;
		std::optional<std::string> m_SceneRequest;
		bool m_QuitRequested = false;
	};

} // namespace Tension
