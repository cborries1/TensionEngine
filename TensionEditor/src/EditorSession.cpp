#include "EditorSession.h"

#include "GameExport.h"

#include "Tension/Renderer/PbrMaterial.h"
#include "Tension/Scene/SceneDocument.h"

#include <cmath>

namespace Tension::Editor
{

	namespace
	{

		bool Finite(float value)
		{
			return std::isfinite(value);
		}

		bool Finite(Vector3 value)
		{
			return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
		}

	} // namespace

	EditorSession::EditorSession()
	{
		std::error_code error;
		m_AssetRoot = std::filesystem::current_path(error);
		m_Viewport.SetAssetRoot(m_AssetRoot);
	}

	void EditorSession::SetAssetRoot(const std::filesystem::path& root)
	{
		m_AssetRoot = root;
		m_Viewport.SetAssetRoot(root);
	}

	void EditorSession::SetViewportSize(std::uint32_t width, std::uint32_t height)
	{
		m_Viewport.SetSize(width, height);
	}

	bool EditorSession::Fail(std::string error)
	{
		m_LastError = std::move(error);
		return false;
	}

	bool EditorSession::Succeed()
	{
		m_LastError.clear();
		return true;
	}

	bool EditorSession::Edited()
	{
		m_Dirty = true;
		return Succeed();
	}

	bool EditorSession::RequireEdit()
	{
		if (m_Playing)
			return Fail("The editor is in play");
		return true;
	}

	bool EditorSession::RequireSelection()
	{
		if (!m_Scene.IsAlive(m_Viewport.GetSelection()))
			return Fail("No entity is selected");
		return true;
	}

	void EditorSession::RememberSelection()
	{
		m_HasPlaySelection = false;
		const Entity selected = m_Viewport.GetSelection();
		if (!m_Scene.IsAlive(selected))
			return;

		m_SelectionPrefab = m_Scene.IsPrefab(selected);
		m_SelectionName = m_SelectionPrefab ? m_Scene.GetPrefabName(selected) : m_Scene.GetTag(selected);
		m_SelectionMatch = 0;
		if (!m_SelectionPrefab)
		{
			for (const Entity entity : m_Scene.GetEntities())
			{
				if (entity == selected)
					break;
				if (!m_Scene.IsPrefab(entity) && m_Scene.GetTag(entity) == m_SelectionName)
					++m_SelectionMatch;
			}
		}

		m_HasPlaySelection = true;
	}

	void EditorSession::RestoreSelection()
	{
		if (!m_HasPlaySelection)
		{
			m_Viewport.ClearSelection();
			return;
		}

		if (m_SelectionPrefab)
		{
			const Entity entity = m_Scene.FindPrefab(m_SelectionName);
			if (entity)
				m_Viewport.Select(entity);
			else
				m_Viewport.ClearSelection();
			return;
		}

		std::size_t match = 0;
		for (const Entity entity : m_Scene.GetEntities())
		{
			if (m_Scene.IsPrefab(entity) || m_Scene.GetTag(entity) != m_SelectionName)
				continue;
			if (match == m_SelectionMatch)
			{
				m_Viewport.Select(entity);
				return;
			}
			++match;
		}

		m_Viewport.ClearSelection();
	}

	Entity EditorSession::CreateEntity(std::string tag)
	{
		if (!RequireEdit())
			return {};

		const Entity entity = m_Scene.CreateEntity(std::move(tag));
		if (!entity)
		{
			Fail(m_Scene.GetLastScriptError().empty() ? "Entity was not created" : m_Scene.GetLastScriptError());
			return {};
		}

		m_Viewport.Select(entity);
		Edited();
		return entity;
	}

	Entity EditorSession::CreatePrefab(std::string name)
	{
		if (!RequireEdit())
			return {};
		if (name.empty())
		{
			Fail("Prefab name is empty");
			return {};
		}
		if (m_Scene.FindPrefab(name))
		{
			Fail("Prefab already exists");
			return {};
		}

		const Entity entity = m_Scene.CreatePrefab(std::move(name));
		if (!entity)
		{
			Fail("Prefab was not created");
			return {};
		}

		m_Viewport.Select(entity);
		Edited();
		return entity;
	}

	bool EditorSession::Select(Entity entity)
	{
		if (!m_Scene.IsAlive(entity))
			return Fail("Entity is not alive");
		m_Viewport.Select(entity);
		return Succeed();
	}

	bool EditorSession::SelectByTag(std::string_view tag)
	{
		const Entity entity = m_Scene.FindEntity(tag);
		if (!entity)
			return Fail("No entity with that tag");
		return Select(entity);
	}

	bool EditorSession::SelectPrefab(std::string_view name)
	{
		const Entity entity = m_Scene.FindPrefab(name);
		if (!entity)
			return Fail("No prefab with that name");
		return Select(entity);
	}

	bool EditorSession::DestroySelection()
	{
		if (!RequireEdit() || !RequireSelection())
			return false;

		const Entity entity = m_Viewport.GetSelection();
		m_Scene.DestroyEntity(entity);
		m_Viewport.ClearSelection();
		return Edited();
	}

	bool EditorSession::SetTag(std::string tag)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		m_Scene.SetTag(m_Viewport.GetSelection(), std::move(tag));
		return Edited();
	}

	bool EditorSession::SetTransform(Vector3 translation, Vector3 eulerRadians, Vector3 scale)
	{
		if (!SetTranslation(translation))
			return false;
		if (!SetRotationEuler(eulerRadians))
			return false;
		return SetScale(scale);
	}

	bool EditorSession::SetTranslation(Vector3 translation)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		if (!Finite(translation))
			return Fail("Translation is not finite");
		m_Scene.SetTranslation(m_Viewport.GetSelection(), translation);
		return Edited();
	}

	bool EditorSession::SetRotationEuler(Vector3 eulerRadians)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		if (!Finite(eulerRadians))
			return Fail("Rotation is not finite");
		m_Scene.SetRotationEuler(m_Viewport.GetSelection(), eulerRadians);
		return Edited();
	}

	bool EditorSession::SetScale(Vector3 scale)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		if (!Finite(scale))
			return Fail("Scale is not finite");
		m_Scene.SetScale(m_Viewport.GetSelection(), scale);
		return Edited();
	}

	bool EditorSession::AddRigidBody(BodyType type)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		m_Scene.AddRigidBody(m_Viewport.GetSelection(), type);
		return Edited();
	}

	bool EditorSession::SetMass(float mass)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		if (!Finite(mass))
			return Fail("Mass is not finite");
		if (m_Scene.TryGetComponent<RigidBodyComponent>(m_Viewport.GetSelection()) == nullptr)
			return Fail("Entity has no rigid body");
		m_Scene.SetMass(m_Viewport.GetSelection(), mass);
		return Edited();
	}

	bool EditorSession::SetDamping(float linear, float angular)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		if (!Finite(linear) || !Finite(angular))
			return Fail("Damping is not finite");
		if (m_Scene.TryGetComponent<RigidBodyComponent>(m_Viewport.GetSelection()) == nullptr)
			return Fail("Entity has no rigid body");
		m_Scene.SetLinearDamping(m_Viewport.GetSelection(), linear);
		m_Scene.SetAngularDamping(m_Viewport.GetSelection(), angular);
		return Edited();
	}

	bool EditorSession::SetGravityEnabled(bool enabled)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		if (m_Scene.TryGetComponent<RigidBodyComponent>(m_Viewport.GetSelection()) == nullptr)
			return Fail("Entity has no rigid body");
		m_Scene.SetGravityEnabled(m_Viewport.GetSelection(), enabled);
		return Edited();
	}

	bool EditorSession::SetRotationLocked(bool locked)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		if (m_Scene.TryGetComponent<RigidBodyComponent>(m_Viewport.GetSelection()) == nullptr)
			return Fail("Entity has no rigid body");
		m_Scene.SetRotationLocked(m_Viewport.GetSelection(), locked);
		return Edited();
	}

	bool EditorSession::SetLinearVelocity(Vector3 velocity)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		if (!Finite(velocity))
			return Fail("Velocity is not finite");
		if (m_Scene.TryGetComponent<RigidBodyComponent>(m_Viewport.GetSelection()) == nullptr)
			return Fail("Entity has no rigid body");
		m_Scene.SetLinearVelocity(m_Viewport.GetSelection(), velocity);
		return Edited();
	}

	bool EditorSession::SetAngularVelocity(Vector3 velocity)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		if (!Finite(velocity))
			return Fail("Angular velocity is not finite");
		if (m_Scene.TryGetComponent<RigidBodyComponent>(m_Viewport.GetSelection()) == nullptr)
			return Fail("Entity has no rigid body");
		m_Scene.SetAngularVelocity(m_Viewport.GetSelection(), velocity);
		return Edited();
	}

	bool EditorSession::SetBoxCollider(BoxColliderComponent collider)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		m_Scene.SetBoxCollider(m_Viewport.GetSelection(), std::move(collider));
		return Edited();
	}

	bool EditorSession::SetSphereCollider(SphereColliderComponent collider)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		m_Scene.SetSphereCollider(m_Viewport.GetSelection(), std::move(collider));
		return Edited();
	}

	bool EditorSession::SetCapsuleCollider(CapsuleColliderComponent collider)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		m_Scene.SetCapsuleCollider(m_Viewport.GetSelection(), std::move(collider));
		return Edited();
	}

	bool EditorSession::SetFriction(float friction)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		if (!Finite(friction))
			return Fail("Friction is not finite");

		const Entity entity = m_Viewport.GetSelection();
		const bool hasBox = m_Scene.HasComponent<BoxColliderComponent>(entity);
		const bool hasSphere = m_Scene.HasComponent<SphereColliderComponent>(entity);
		const bool hasCapsule = m_Scene.HasComponent<CapsuleColliderComponent>(entity);
		if (!hasBox && !hasSphere && !hasCapsule)
			return Fail("Entity has no collider");

		if (BoxColliderComponent* box = m_Scene.TryGetComponent<BoxColliderComponent>(entity))
		{
			box->Friction = friction;
			m_Scene.SetBoxCollider(entity, *box);
		}
		if (SphereColliderComponent* sphere = m_Scene.TryGetComponent<SphereColliderComponent>(entity))
		{
			sphere->Friction = friction;
			m_Scene.SetSphereCollider(entity, *sphere);
		}
		if (CapsuleColliderComponent* capsule = m_Scene.TryGetComponent<CapsuleColliderComponent>(entity))
		{
			capsule->Friction = friction;
			m_Scene.SetCapsuleCollider(entity, *capsule);
		}
		return Edited();
	}

	bool EditorSession::SetRestitution(float restitution)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		if (!Finite(restitution))
			return Fail("Restitution is not finite");

		const Entity entity = m_Viewport.GetSelection();
		const bool hasBox = m_Scene.HasComponent<BoxColliderComponent>(entity);
		const bool hasSphere = m_Scene.HasComponent<SphereColliderComponent>(entity);
		const bool hasCapsule = m_Scene.HasComponent<CapsuleColliderComponent>(entity);
		if (!hasBox && !hasSphere && !hasCapsule)
			return Fail("Entity has no collider");

		if (BoxColliderComponent* box = m_Scene.TryGetComponent<BoxColliderComponent>(entity))
		{
			box->Restitution = restitution;
			m_Scene.SetBoxCollider(entity, *box);
		}
		if (SphereColliderComponent* sphere = m_Scene.TryGetComponent<SphereColliderComponent>(entity))
		{
			sphere->Restitution = restitution;
			m_Scene.SetSphereCollider(entity, *sphere);
		}
		if (CapsuleColliderComponent* capsule = m_Scene.TryGetComponent<CapsuleColliderComponent>(entity))
		{
			capsule->Restitution = restitution;
			m_Scene.SetCapsuleCollider(entity, *capsule);
		}
		return Edited();
	}

	bool EditorSession::SetTrigger(bool trigger)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;

		const Entity entity = m_Viewport.GetSelection();
		const bool hasBox = m_Scene.HasComponent<BoxColliderComponent>(entity);
		const bool hasSphere = m_Scene.HasComponent<SphereColliderComponent>(entity);
		const bool hasCapsule = m_Scene.HasComponent<CapsuleColliderComponent>(entity);
		if (!hasBox && !hasSphere && !hasCapsule)
			return Fail("Entity has no collider");

		if (BoxColliderComponent* box = m_Scene.TryGetComponent<BoxColliderComponent>(entity))
		{
			box->IsTrigger = trigger;
			m_Scene.SetBoxCollider(entity, *box);
		}
		if (SphereColliderComponent* sphere = m_Scene.TryGetComponent<SphereColliderComponent>(entity))
		{
			sphere->IsTrigger = trigger;
			m_Scene.SetSphereCollider(entity, *sphere);
		}
		if (CapsuleColliderComponent* capsule = m_Scene.TryGetComponent<CapsuleColliderComponent>(entity))
		{
			capsule->IsTrigger = trigger;
			m_Scene.SetCapsuleCollider(entity, *capsule);
		}
		return Edited();
	}

	bool EditorSession::RemoveRigidBody()
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		m_Scene.RemoveComponent<RigidBodyComponent>(m_Viewport.GetSelection());
		return Edited();
	}

	bool EditorSession::RemoveColliders()
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		const Entity entity = m_Viewport.GetSelection();
		m_Scene.RemoveComponent<BoxColliderComponent>(entity);
		m_Scene.RemoveComponent<SphereColliderComponent>(entity);
		m_Scene.RemoveComponent<CapsuleColliderComponent>(entity);
		return Edited();
	}

	bool EditorSession::SetScript(std::string source)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;

		const Entity entity = m_Viewport.GetSelection();
		std::string name;
		if (const ScriptComponent* existing = m_Scene.TryGetComponent<ScriptComponent>(entity))
			name = existing->Name;
		m_Scene.SetScript(entity, std::move(source));
		if (ScriptComponent* script = m_Scene.TryGetComponent<ScriptComponent>(entity))
			script->Name = std::move(name);
		return Edited();
	}

	bool EditorSession::SetScriptName(std::string name)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;

		ScriptComponent* script = m_Scene.TryGetComponent<ScriptComponent>(m_Viewport.GetSelection());
		if (script == nullptr)
			return Fail("Entity has no script");

		script->Name = std::move(name);
		return Edited();
	}

	bool EditorSession::RemoveScript()
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		m_Scene.RemoveComponent<ScriptComponent>(m_Viewport.GetSelection());
		return Edited();
	}

	std::filesystem::path EditorSession::ResolveAsset(const std::filesystem::path& path) const
	{
		std::error_code error;
		if (path.is_absolute())
			return std::filesystem::exists(path, error) ? path : std::filesystem::path{};

		if (!m_AssetRoot.empty())
		{
			const std::filesystem::path rooted = m_AssetRoot / path;
			if (std::filesystem::exists(rooted, error))
				return rooted;
		}

		if (std::filesystem::exists(path, error))
			return path;
		return {};
	}

	bool EditorSession::SetMesh(std::string assetPath)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;

		const Entity entity = m_Viewport.GetSelection();
		if (assetPath.empty())
		{
			m_Scene.RemoveComponent<MeshComponent>(entity);
			return Edited();
		}

		const std::filesystem::path resolved = ResolveAsset(assetPath);
		if (resolved.empty())
			return Fail("Mesh file is missing");

		std::string importError;
		if (m_Meshes.Load(resolved, importError) == nullptr)
			return Fail(importError.empty() ? "Mesh import failed" : importError);

		MeshComponent mesh;
		mesh.AssetPath = std::move(assetPath);
		m_Scene.AddComponent(entity, std::move(mesh));
		return Edited();
	}

	bool EditorSession::RemoveMesh()
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		m_Scene.RemoveComponent<MeshComponent>(m_Viewport.GetSelection());
		return Edited();
	}

	bool EditorSession::SetMaterial(MaterialComponent material)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		if (!std::isfinite(material.BaseColorFactor.x) || !std::isfinite(material.BaseColorFactor.y) ||
			!std::isfinite(material.BaseColorFactor.z) || !std::isfinite(material.BaseColorFactor.w) ||
			!Finite(material.MetallicFactor) || !Finite(material.RoughnessFactor) || !Finite(material.EmissiveFactor))
			return Fail("Material value is not finite");

		material.MetallicFactor = SaturateFactor(material.MetallicFactor);
		material.RoughnessFactor = SaturateFactor(material.RoughnessFactor);
		m_Scene.AddComponent(m_Viewport.GetSelection(), std::move(material));
		return Edited();
	}

	bool EditorSession::RemoveMaterial()
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		m_Scene.RemoveComponent<MaterialComponent>(m_Viewport.GetSelection());
		return Edited();
	}

	bool EditorSession::SetGravity(Vector3 gravity)
	{
		if (!RequireEdit())
			return false;
		if (!Finite(gravity))
			return Fail("Gravity is not finite");
		m_Scene.SetGravity(gravity);
		return Edited();
	}

	bool EditorSession::Save(const std::filesystem::path& path)
	{
		if (!RequireEdit())
			return false;

		const SceneDocumentResult saved = SceneDocument::Save(m_Scene, path);
		if (!saved.Ok)
			return Fail(saved.Error.empty() ? "Scene was not saved" : saved.Error);

		SetAssetRoot(path.parent_path());
		m_ScenePath = path;
		m_Dirty = false;
		return Succeed();
	}

	bool EditorSession::NewScene()
	{
		if (!RequireEdit())
			return false;
		if (!m_Scene.Clear())
			return Fail(m_Scene.GetLastScriptError().empty() ? "Scene was not cleared" : m_Scene.GetLastScriptError());

		m_Viewport.ClearSelection();
		m_ScenePath.clear();
		m_Dirty = false;
		return Succeed();
	}

	bool EditorSession::Load(const std::filesystem::path& path)
	{
		if (!RequireEdit())
			return false;

		const SceneDocumentResult loaded = SceneDocument::Load(m_Scene, path);
		if (!loaded.Ok)
			return Fail(loaded.Error.empty() ? "Scene was not loaded" : loaded.Error);

		m_Viewport.ClearSelection();
		SetAssetRoot(path.parent_path());
		m_ScenePath = path;
		m_Dirty = false;
		return Succeed();
	}

	bool EditorSession::EnterPlay()
	{
		if (m_Playing)
			return Fail("The editor is already in play");

		std::string text;
		const SceneDocumentResult written = SceneDocument::Write(m_Scene, text);
		if (!written.Ok)
			return Fail(written.Error.empty() ? "Play snapshot failed" : written.Error);

		RememberSelection();
		m_PlaySnapshot = std::move(text);
		m_Playing = true;
		return Succeed();
	}

	bool EditorSession::StopPlay()
	{
		if (!m_Playing)
			return Fail("The editor is not in play");

		const SceneDocumentResult read = SceneDocument::Read(m_Scene, m_PlaySnapshot);
		if (!read.Ok)
			return Fail(read.Error.empty() ? "Play snapshot could not be restored" : read.Error);

		m_Playing = false;
		m_PlaySnapshot.clear();
		RestoreSelection();
		return Succeed();
	}

	void EditorSession::Tick(Timestep timestep)
	{
		if (m_Playing)
			m_Scene.OnUpdate(timestep);
	}

	bool EditorSession::StepPlay(float seconds)
	{
		if (!m_Playing)
			return Fail("The editor is not in play");
		if (!Finite(seconds) || seconds < 0.0f)
			return Fail("Tick seconds must be zero or positive");
		m_Scene.OnUpdate(Timestep(seconds));
		return Succeed();
	}

	std::optional<GizmoHit> EditorSession::PickTranslate(const GizmoRay& ray) const
	{
		return m_Viewport.PickTranslate(m_Scene, ray);
	}

	bool EditorSession::TranslateSelection(const GizmoRay& start, const GizmoRay& current)
	{
		if (!RequireEdit())
			return false;

		std::string error;
		if (!m_Viewport.Translate(m_Scene, start, current, error))
			return Fail(error);
		return Edited();
	}

	RenderWorld EditorSession::BuildRenderWorld(std::string& error)
	{
		return m_Viewport.BuildRenderWorld(m_Scene, m_Meshes, error);
	}

	bool EditorSession::ExportRuntime(const std::filesystem::path& directory,
									  const std::filesystem::path& runtimeExecutable)
	{
		if (!RequireEdit())
			return false;

		GameExportRequest request;
		request.Source = &m_Scene;
		request.AssetRoot = m_AssetRoot;
		request.OutputDirectory = directory;
		request.RuntimeExecutable = runtimeExecutable;
		const GameExportResult exported = ExportGame(request);
		if (!exported.Ok)
			return Fail(exported.Error.empty() ? "Export failed" : exported.Error);
		return Succeed();
	}

	ViewportAction EditorSession::ApplyViewportPointer(const ViewportPointer& pointer)
	{
		const ViewportAction action = m_Viewport.ApplyPointer(m_Scene, m_Meshes, pointer, !m_Playing);
		if (action.TransformChanged)
			m_Dirty = true;
		if (action.TransformChanged || action.SelectionChanged)
			m_LastError.clear();
		return action;
	}

} // namespace Tension::Editor
