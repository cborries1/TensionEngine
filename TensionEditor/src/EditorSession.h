#pragma once

#include "EditorViewport.h"

#include "Tension/Core/Timestep.h"
#include "Tension/Scene/Components.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace Tension::Editor
{

	// Authoring session shared by the command file and the graphical editor.
	// Play runs Scene::OnUpdate. Stop restores the scene from the moment play began.
	// Editing commands fail while play is active. The viewport pointer still orbits the camera.
	class EditorSession
	{
	public:
		EditorSession();

		Scene& GetScene()
		{
			return m_Scene;
		}
		const Scene& GetScene() const
		{
			return m_Scene;
		}

		EditorViewport& GetViewport()
		{
			return m_Viewport;
		}
		const EditorViewport& GetViewport() const
		{
			return m_Viewport;
		}

		bool IsPlaying() const
		{
			return m_Playing;
		}
		const std::string& GetLastError() const
		{
			return m_LastError;
		}
		const std::filesystem::path& GetAssetRoot() const
		{
			return m_AssetRoot;
		}
		Entity GetSelection() const
		{
			return m_Viewport.GetSelection();
		}

		void SetAssetRoot(const std::filesystem::path& root);
		void SetViewportSize(std::uint32_t width, std::uint32_t height);

		Entity CreateEntity(std::string tag);
		Entity CreatePrefab(std::string name);
		bool Select(Entity entity);
		bool SelectByTag(std::string_view tag);
		bool SelectPrefab(std::string_view name);
		bool DestroySelection();

		bool SetTag(std::string tag);
		bool SetTransform(Vector3 translation, Vector3 eulerRadians, Vector3 scale);
		bool SetTranslation(Vector3 translation);
		bool SetRotationEuler(Vector3 eulerRadians);
		bool SetScale(Vector3 scale);

		bool AddRigidBody(BodyType type);
		bool SetMass(float mass);
		bool SetDamping(float linear, float angular);
		bool SetGravityEnabled(bool enabled);
		bool SetRotationLocked(bool locked);
		bool SetLinearVelocity(Vector3 velocity);
		bool SetAngularVelocity(Vector3 velocity);
		bool SetBoxCollider(BoxColliderComponent collider);
		bool SetSphereCollider(SphereColliderComponent collider);
		bool SetCapsuleCollider(CapsuleColliderComponent collider);
		bool SetFriction(float friction);
		bool SetRestitution(float restitution);
		bool SetTrigger(bool trigger);
		bool RemoveRigidBody();
		bool RemoveColliders();
		bool SetScript(std::string source);
		bool SetScriptName(std::string name);
		bool RemoveScript();
		bool SetMesh(std::string assetPath);
		bool RemoveMesh();
		bool SetMaterial(MaterialComponent material);
		bool RemoveMaterial();
		bool SetGravity(Vector3 gravity);

		bool IsDirty() const
		{
			return m_Dirty;
		}
		const std::filesystem::path& GetScenePath() const
		{
			return m_ScenePath;
		}

		bool NewScene();
		bool Save(const std::filesystem::path& path);
		bool Load(const std::filesystem::path& path);

		bool EnterPlay();
		bool StopPlay();
		void Tick(Timestep timestep);
		bool StepPlay(float seconds);

		std::optional<GizmoHit> PickTranslate(const GizmoRay& ray) const;
		bool TranslateSelection(const GizmoRay& start, const GizmoRay& current);
		ViewportAction ApplyViewportPointer(const ViewportPointer& pointer);

		RenderWorld BuildRenderWorld(std::string& error);

		bool ExportRuntime(const std::filesystem::path& directory, const std::filesystem::path& runtimeExecutable);

		std::filesystem::path ResolveAsset(const std::filesystem::path& path) const;

	private:
		bool Fail(std::string error);
		bool Succeed();
		bool Edited();
		bool RequireEdit();
		bool RequireSelection();
		void RememberSelection();
		void RestoreSelection();

		Scene m_Scene;
		EditorViewport m_Viewport;
		MeshLibrary m_Meshes;
		std::filesystem::path m_AssetRoot;
		std::filesystem::path m_ScenePath;
		std::string m_PlaySnapshot;
		std::string m_SelectionName;
		std::size_t m_SelectionMatch = 0;
		bool m_SelectionPrefab = false;
		bool m_HasPlaySelection = false;
		bool m_Playing = false;
		bool m_Dirty = false;
		std::string m_LastError;
	};

} // namespace Tension::Editor
