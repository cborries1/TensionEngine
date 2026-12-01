#include "EditorSession.h"

#include "GameExport.h"

#include "Tension/Core/Log.h"
#include "Tension/Renderer/PbrMaterial.h"
#include "Tension/Scene/SceneDocument.h"
#include "Tension/Scene/SceneView.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <optional>
#include <sstream>
#include <vector>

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

		Quaternion LookRotation(Vector3 direction)
		{
			direction = SafeNormalize(direction, Vector3(0.0f, 0.0f, -1.0f));
			const Vector3 up = std::abs(direction.y) > 0.9f ? Vector3(0.0f, 0.0f, 1.0f) : Vector3(0.0f, 1.0f, 0.0f);
			return glm::quatLookAt(direction, up);
		}

		bool ReadJsonString(const std::string& text, std::size_t& index, std::string& value)
		{
			if (index >= text.size() || text[index] != '"')
				return false;

			++index;
			value.clear();
			while (index < text.size())
			{
				const char character = text[index++];
				if (character == '\\')
				{
					if (index >= text.size())
						return false;
					value.push_back(text[index++]);
					continue;
				}
				if (character == '"')
					return true;
				value.push_back(character);
			}
			return false;
		}

		void CollectRelativeUris(const std::string& json, std::vector<std::string>& uris)
		{
			std::size_t cursor = 0;
			while ((cursor = json.find("\"uri\"", cursor)) != std::string::npos)
			{
				const std::size_t colon = json.find(':', cursor + 5);
				if (colon == std::string::npos)
					return;
				std::size_t quote = json.find('"', colon + 1);
				if (quote == std::string::npos)
					return;
				std::string uri;
				if (!ReadJsonString(json, quote, uri))
					return;
				cursor = quote;
				if (uri.empty() || uri.rfind("data:", 0) == 0 || uri.find("://") != std::string::npos)
					continue;
				uris.push_back(uri);
			}
		}

		bool CopyFileTo(const std::filesystem::path& source, const std::filesystem::path& destination,
						std::string& error)
		{
			std::error_code copyError;
			if (std::filesystem::exists(destination, copyError))
			{
				std::error_code same;
				if (std::filesystem::equivalent(source, destination, same))
					return true;
			}

			std::filesystem::create_directories(destination.parent_path(), copyError);
			std::filesystem::copy_file(source, destination, std::filesystem::copy_options::overwrite_existing,
									   copyError);
			if (copyError)
			{
				error = copyError.message();
				return false;
			}
			return true;
		}

		bool ReadText(const std::filesystem::path& path, std::string& text, std::string& error)
		{
			std::ifstream file(path, std::ios::binary);
			if (!file)
			{
				error = "File could not be opened";
				return false;
			}

			std::ostringstream buffer;
			buffer << file.rdbuf();
			if (!buffer)
			{
				error = "File could not be read";
				return false;
			}

			text = buffer.str();
			return true;
		}

	} // namespace

	EditorSession::EditorSession()
	{
		std::error_code error;
		m_AssetRoot = std::filesystem::current_path(error);
		m_Viewport.SetAssetRoot(m_AssetRoot);
		RememberSaved();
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

	bool EditorSession::FillSnapshot(EditorSnapshot& snapshot) const
	{
		const SceneDocumentResult written = SceneDocument::Write(m_Scene, snapshot.Document);
		if (!written.Ok)
			return false;

		snapshot.SavedDocument = m_SavedDocument;
		snapshot.ScenePath = m_ScenePath;
		snapshot.AssetRoot = m_AssetRoot;
		snapshot.HasSelection = false;
		snapshot.SelectionName.clear();
		snapshot.SelectionMatch = 0;
		snapshot.SelectionPrefab = false;

		const Entity selected = m_Viewport.GetSelection();
		if (!m_Scene.IsAlive(selected))
			return true;

		snapshot.HasSelection = true;
		snapshot.SelectionPrefab = m_Scene.IsPrefab(selected);
		snapshot.SelectionName = snapshot.SelectionPrefab ? m_Scene.GetPrefabName(selected) : m_Scene.GetTag(selected);
		if (snapshot.SelectionPrefab)
			return true;

		for (const Entity entity : m_Scene.GetEntities())
		{
			if (entity == selected)
				break;
			if (!m_Scene.IsPrefab(entity) && m_Scene.GetTag(entity) == snapshot.SelectionName)
				++snapshot.SelectionMatch;
		}

		return true;
	}

	std::optional<EditorSession::EditorSnapshot> EditorSession::TakeUndoSnapshot()
	{
		if (m_Restoring || m_UndoBatch > 0)
			return std::nullopt;

		EditorSnapshot snapshot;
		if (!FillSnapshot(snapshot))
			return std::nullopt;
		return snapshot;
	}

	void EditorSession::PushUndo(EditorSnapshot snapshot)
	{
		m_Undo.push_back(std::move(snapshot));
		if (m_Undo.size() > 64)
			m_Undo.erase(m_Undo.begin());
		m_Redo.clear();
	}

	void EditorSession::RememberSaved()
	{
		std::string text;
		const SceneDocumentResult written = SceneDocument::Write(m_Scene, text);
		if (written.Ok)
			m_SavedDocument = std::move(text);
	}

	bool EditorSession::MatchesSaved() const
	{
		std::string text;
		const SceneDocumentResult written = SceneDocument::Write(m_Scene, text);
		return written.Ok && text == m_SavedDocument;
	}

	bool EditorSession::RestoreSnapshot(const EditorSnapshot& snapshot)
	{
		m_Restoring = true;
		const SceneDocumentResult read = SceneDocument::Read(m_Scene, snapshot.Document);
		m_Restoring = false;
		if (!read.Ok)
			return Fail(read.Error.empty() ? "Scene snapshot could not be restored" : read.Error);

		m_SavedDocument = snapshot.SavedDocument;
		m_ScenePath = snapshot.ScenePath;
		SetAssetRoot(snapshot.AssetRoot);
		m_HasPlaySelection = snapshot.HasSelection;
		m_SelectionPrefab = snapshot.SelectionPrefab;
		m_SelectionName = snapshot.SelectionName;
		m_SelectionMatch = snapshot.SelectionMatch;
		RestoreSelection();
		m_Dirty = !MatchesSaved();
		return Succeed();
	}

	bool EditorSession::DocumentMatches(const EditorSnapshot& snapshot) const
	{
		std::string text;
		const SceneDocumentResult written = SceneDocument::Write(m_Scene, text);
		return written.Ok && text == snapshot.Document;
	}

	bool EditorSession::CommitEdit(std::optional<EditorSnapshot> before)
	{
		if (!m_Restoring)
		{
			const bool inBatch = m_UndoBatch > 0;
			if (inBatch)
			{
				if (m_BatchBefore.has_value())
					m_BatchChanged = !DocumentMatches(*m_BatchBefore);
				else
					m_BatchChanged = true;
			}
			else if (before.has_value() && !DocumentMatches(*before))
			{
				PushUndo(std::move(*before));
			}
		}

		m_Dirty = !MatchesSaved();
		return Succeed();
	}

	void EditorSession::BeginCoalesce()
	{
		if (m_Playing || m_Restoring)
			return;
		if (m_UndoBatch == 0)
		{
			m_BatchBefore = TakeUndoSnapshot();
			m_BatchChanged = false;
		}
		++m_UndoBatch;
	}

	void EditorSession::EndCoalesce()
	{
		if (m_UndoBatch == 0)
			return;

		--m_UndoBatch;
		if (m_UndoBatch > 0)
			return;

		if (m_BatchChanged && m_BatchBefore.has_value())
			PushUndo(std::move(*m_BatchBefore));
		m_BatchBefore.reset();
		m_BatchChanged = false;
	}

	bool EditorSession::CanUndo() const
	{
		return !m_Playing && (!m_Undo.empty() || (m_UndoBatch > 0 && m_BatchChanged));
	}

	bool EditorSession::CanRedo() const
	{
		return !m_Playing && m_UndoBatch == 0 && !m_Redo.empty();
	}

	bool EditorSession::Undo()
	{
		if (!RequireEdit())
			return false;

		while (m_UndoBatch > 0)
			EndCoalesce();
		if (m_Undo.empty())
			return Fail("Nothing to undo");

		EditorSnapshot current;
		if (!FillSnapshot(current))
			return Fail("Undo snapshot failed");

		EditorSnapshot previous = std::move(m_Undo.back());
		m_Undo.pop_back();
		if (!RestoreSnapshot(previous))
		{
			m_Undo.push_back(std::move(previous));
			return false;
		}

		m_Redo.push_back(std::move(current));
		return true;
	}

	bool EditorSession::Redo()
	{
		if (!RequireEdit())
			return false;
		if (m_Redo.empty())
			return Fail("Nothing to redo");

		EditorSnapshot current;
		if (!FillSnapshot(current))
			return Fail("Redo snapshot failed");

		EditorSnapshot next = std::move(m_Redo.back());
		m_Redo.pop_back();
		if (!RestoreSnapshot(next))
		{
			m_Redo.push_back(std::move(next));
			return false;
		}

		m_Undo.push_back(std::move(current));
		return true;
	}

	std::string EditorSession::UniqueTag(std::string base) const
	{
		const std::string first = base + " Copy";
		if (!m_Scene.FindEntity(first))
			return first;

		for (int index = 2; index < 1000; ++index)
		{
			const std::string candidate = base + " Copy " + std::to_string(index);
			if (!m_Scene.FindEntity(candidate))
				return candidate;
		}

		return first;
	}

	std::string EditorSession::AvailableTag(std::string base) const
	{
		if (base.empty())
			base = "Entity";
		if (!m_Scene.FindEntity(base))
			return base;

		for (int index = 2; index < 1000; ++index)
		{
			const std::string candidate = base + " " + std::to_string(index);
			if (!m_Scene.FindEntity(candidate))
				return candidate;
		}

		return base + " " + std::to_string(m_Scene.GetEntityCount() + 1);
	}

	std::string EditorSession::AssetReference(const std::filesystem::path& resolved) const
	{
		if (!m_AssetRoot.empty())
		{
			std::error_code error;
			const std::filesystem::path relative = std::filesystem::relative(resolved, m_AssetRoot, error);
			const std::string text = relative.generic_string();
			if (!error && !text.empty() && text != "." && text.find("..") == std::string::npos)
				return text;
		}

		return resolved.generic_string();
	}

	std::string EditorSession::UniquePrefabName(std::string base) const
	{
		const std::string first = base + " Copy";
		if (!m_Scene.FindPrefab(first))
			return first;

		for (int index = 2; index < 1000; ++index)
		{
			const std::string candidate = base + " Copy " + std::to_string(index);
			if (!m_Scene.FindPrefab(candidate))
				return candidate;
		}

		return first;
	}

	void EditorSession::CopyAuthored(Entity source, Entity destination)
	{
		m_Scene.SetTranslation(destination, m_Scene.GetTranslation(source));
		m_Scene.SetRotationEuler(destination, m_Scene.GetRotationEuler(source));
		m_Scene.SetScale(destination, m_Scene.GetScale(source));
		if (const MeshComponent* mesh = m_Scene.TryGetComponent<MeshComponent>(source))
			m_Scene.AddComponent(destination, *mesh);
		if (const MaterialComponent* material = m_Scene.TryGetComponent<MaterialComponent>(source))
			m_Scene.AddComponent(destination, *material);
		if (const RigidBodyComponent* body = m_Scene.TryGetComponent<RigidBodyComponent>(source))
		{
			m_Scene.AddRigidBody(destination, body->Type);
			m_Scene.SetMass(destination, body->Mass);
			m_Scene.SetLinearDamping(destination, body->LinearDamping);
			m_Scene.SetAngularDamping(destination, body->AngularDamping);
			m_Scene.SetGravityEnabled(destination, body->GravityEnabled);
			m_Scene.SetRotationLocked(destination, body->RotationLocked);
			m_Scene.SetLinearVelocity(destination, body->LinearVelocity);
			m_Scene.SetAngularVelocity(destination, body->AngularVelocity);
		}
		if (const BoxColliderComponent* box = m_Scene.TryGetComponent<BoxColliderComponent>(source))
			m_Scene.SetBoxCollider(destination, *box);
		if (const SphereColliderComponent* sphere = m_Scene.TryGetComponent<SphereColliderComponent>(source))
			m_Scene.SetSphereCollider(destination, *sphere);
		if (const CapsuleColliderComponent* capsule = m_Scene.TryGetComponent<CapsuleColliderComponent>(source))
			m_Scene.SetCapsuleCollider(destination, *capsule);
		if (const ScriptComponent* script = m_Scene.TryGetComponent<ScriptComponent>(source))
		{
			m_Scene.SetScript(destination, script->Source);
			if (ScriptComponent* copied = m_Scene.TryGetComponent<ScriptComponent>(destination))
				copied->Name = script->Name;
		}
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

		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		const Entity entity = m_Scene.CreateEntity(std::move(tag));
		if (!entity)
		{
			Fail(m_Scene.GetLastScriptError().empty() ? "Entity was not created" : m_Scene.GetLastScriptError());
			return {};
		}

		m_Viewport.Select(entity);
		CommitEdit(before);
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

		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		const Entity entity = m_Scene.CreatePrefab(std::move(name));
		if (!entity)
		{
			Fail("Prefab was not created");
			return {};
		}

		m_Viewport.Select(entity);
		CommitEdit(before);
		return entity;
	}

	Entity EditorSession::CreateShape(PrimitiveShape shape)
	{
		if (!RequireEdit())
			return {};

		const char* tag = "Cube";
		if (shape == PrimitiveShape::Sphere)
			tag = "Sphere";
		else if (shape == PrimitiveShape::Plane)
			tag = "Plane";

		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		const Entity entity = m_Scene.CreateEntity(tag);
		if (!entity)
		{
			Fail(m_Scene.GetLastScriptError().empty() ? "Shape was not created" : m_Scene.GetLastScriptError());
			return {};
		}

		PrimitiveComponent primitive;
		primitive.Shape = shape;
		primitive.Size = shape == PrimitiveShape::Plane ? Vector3(4.0f, 0.0f, 4.0f) : Vector3(1.0f);
		m_Scene.AddComponent(entity, primitive);
		MatchShapeCollider(entity, primitive, true);
		if (shape == PrimitiveShape::Plane)
			m_Scene.AddRigidBody(entity, BodyType::Static);

		m_Viewport.Select(entity);
		CommitEdit(before);
		return entity;
	}

	Entity EditorSession::CreateCamera()
	{
		if (!RequireEdit())
			return {};

		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		const Entity entity = m_Scene.CreateEntity(AvailableTag("Camera"));
		if (!entity)
		{
			Fail(m_Scene.GetLastScriptError().empty() ? "Camera was not created" : m_Scene.GetLastScriptError());
			return {};
		}

		const Vector3 position(0.0f, 2.0f, 6.0f);
		m_Scene.SetTranslation(entity, position);
		m_Scene.SetRotationEuler(entity, glm::eulerAngles(LookRotation(-position)));
		CameraComponent camera;
		camera.Primary = true;
		for (const Entity other : m_Scene.GetEntities())
		{
			if (other == entity)
				continue;
			if (CameraComponent* existing = m_Scene.TryGetComponent<CameraComponent>(other))
				existing->Primary = false;
		}
		m_Scene.AddComponent(entity, camera);
		m_Viewport.Select(entity);
		CommitEdit(before);
		return entity;
	}

	Entity EditorSession::CreateLight()
	{
		if (!RequireEdit())
			return {};

		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		const Entity entity = m_Scene.CreateEntity(AvailableTag("Light"));
		if (!entity)
		{
			Fail(m_Scene.GetLastScriptError().empty() ? "Light was not created" : m_Scene.GetLastScriptError());
			return {};
		}

		m_Scene.SetRotationEuler(entity, glm::eulerAngles(LookRotation(Vector3(-0.3f, -1.0f, -0.2f))));
		m_Scene.AddComponent(entity, DirectionalLightComponent{});
		m_Viewport.Select(entity);
		CommitEdit(before);
		return entity;
	}

	Entity EditorSession::CreatePointLight()
	{
		if (!RequireEdit())
			return {};

		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		const Entity entity = m_Scene.CreateEntity(AvailableTag("Point Light"));
		if (!entity)
		{
			Fail("Light was not created");
			return {};
		}

		m_Scene.SetTranslation(entity, m_Viewport.GetPivot() + Vector3(0.0f, 2.0f, 0.0f));
		m_Scene.AddComponent(entity, PointLightComponent{});
		m_Viewport.Select(entity);
		CommitEdit(before);
		return entity;
	}

	Entity EditorSession::CreateSpotLight()
	{
		if (!RequireEdit())
			return {};

		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		const Entity entity = m_Scene.CreateEntity(AvailableTag("Spot Light"));
		if (!entity)
		{
			Fail("Light was not created");
			return {};
		}

		m_Scene.SetTranslation(entity, m_Viewport.GetPivot() + Vector3(0.0f, 4.0f, 0.0f));
		m_Scene.SetRotationEuler(entity, Vector3(-Pi * 0.5f, 0.0f, 0.0f));
		m_Scene.AddComponent(entity, SpotLightComponent{});
		m_Viewport.Select(entity);
		CommitEdit(before);
		return entity;
	}

	Entity EditorSession::DuplicateSelection()
	{
		if (!RequireEdit() || !RequireSelection())
			return {};

		const Entity source = m_Viewport.GetSelection();
		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		Entity copy;
		if (m_Scene.IsPrefab(source))
		{
			copy = m_Scene.CreatePrefab(UniquePrefabName(m_Scene.GetPrefabName(source)));
			if (!copy)
			{
				Fail("Prefab was not duplicated");
				return {};
			}
			CopyAuthored(source, copy);
		}
		else
		{
			copy = m_Scene.SpawnEntity(source);
			if (!copy)
			{
				Fail(m_Scene.GetLastScriptError().empty() ? "Entity was not duplicated" : m_Scene.GetLastScriptError());
				return {};
			}
			m_Scene.SetTag(copy, UniqueTag(m_Scene.GetTag(source)));
		}

		Vector3 translation = m_Scene.GetTranslation(copy);
		translation.x += 0.5f;
		m_Scene.SetTranslation(copy, translation);
		m_Viewport.Select(copy);
		CommitEdit(before);
		return copy;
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

		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		const Entity entity = m_Viewport.GetSelection();
		m_Scene.DestroyEntity(entity);
		m_Viewport.ClearSelection();
		return CommitEdit(before);
	}

	bool EditorSession::SetTag(std::string tag)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		m_Scene.SetTag(m_Viewport.GetSelection(), std::move(tag));
		return CommitEdit(before);
	}

	bool EditorSession::SetTransform(Vector3 translation, Vector3 eulerRadians, Vector3 scale)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		if (!Finite(translation) || !Finite(eulerRadians) || !Finite(scale))
			return Fail("Transform is not finite");

		BeginCoalesce();
		const bool applied = SetTranslation(translation) && SetRotationEuler(eulerRadians) && SetScale(scale);
		EndCoalesce();
		return applied;
	}

	bool EditorSession::SetTranslation(Vector3 translation)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		if (!Finite(translation))
			return Fail("Translation is not finite");
		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		m_Scene.MoveWithChildren(m_Viewport.GetSelection(), translation);
		return CommitEdit(before);
	}

	bool EditorSession::SetParent(Entity child, Entity parent)
	{
		if (!RequireEdit())
			return false;
		if (!m_Scene.IsAlive(child))
			return Fail("Entity is not alive");
		if (parent.IsValid() && !m_Scene.IsAlive(parent))
			return Fail("Parent is not alive");

		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		if (!m_Scene.SetParent(child, parent))
			return Fail("Parent would create a cycle");
		return CommitEdit(before);
	}

	bool EditorSession::FrameSelection()
	{
		if (!m_Scene.IsAlive(GetSelection()))
			return Fail("No entity is selected");
		m_Viewport.FrameSelection(m_Scene, m_Meshes);
		return Succeed();
	}

	Bounds EditorSession::SelectionBounds()
	{
		return m_Viewport.WorldBounds(m_Scene, m_Meshes, GetSelection());
	}

	bool EditorSession::SetRotationEuler(Vector3 eulerRadians)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		if (!Finite(eulerRadians))
			return Fail("Rotation is not finite");
		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		m_Scene.RotateWithChildren(m_Viewport.GetSelection(), Quaternion(eulerRadians));
		return CommitEdit(before);
	}

	bool EditorSession::SetScale(Vector3 scale)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		if (!Finite(scale))
			return Fail("Scale is not finite");
		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		m_Scene.ScaleWithChildren(m_Viewport.GetSelection(), scale);
		return CommitEdit(before);
	}

	bool EditorSession::AddRigidBody(BodyType type)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		m_Scene.AddRigidBody(m_Viewport.GetSelection(), type);
		return CommitEdit(before);
	}

	bool EditorSession::SetMass(float mass)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		if (!Finite(mass))
			return Fail("Mass is not finite");
		if (m_Scene.TryGetComponent<RigidBodyComponent>(m_Viewport.GetSelection()) == nullptr)
			return Fail("Entity has no rigid body");
		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		m_Scene.SetMass(m_Viewport.GetSelection(), mass);
		return CommitEdit(before);
	}

	bool EditorSession::SetDamping(float linear, float angular)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		if (!Finite(linear) || !Finite(angular))
			return Fail("Damping is not finite");
		if (m_Scene.TryGetComponent<RigidBodyComponent>(m_Viewport.GetSelection()) == nullptr)
			return Fail("Entity has no rigid body");
		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		m_Scene.SetLinearDamping(m_Viewport.GetSelection(), linear);
		m_Scene.SetAngularDamping(m_Viewport.GetSelection(), angular);
		return CommitEdit(before);
	}

	bool EditorSession::SetGravityEnabled(bool enabled)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		if (m_Scene.TryGetComponent<RigidBodyComponent>(m_Viewport.GetSelection()) == nullptr)
			return Fail("Entity has no rigid body");
		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		m_Scene.SetGravityEnabled(m_Viewport.GetSelection(), enabled);
		return CommitEdit(before);
	}

	bool EditorSession::SetRotationLocked(bool locked)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		if (m_Scene.TryGetComponent<RigidBodyComponent>(m_Viewport.GetSelection()) == nullptr)
			return Fail("Entity has no rigid body");
		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		m_Scene.SetRotationLocked(m_Viewport.GetSelection(), locked);
		return CommitEdit(before);
	}

	bool EditorSession::SetLinearVelocity(Vector3 velocity)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		if (!Finite(velocity))
			return Fail("Velocity is not finite");
		if (m_Scene.TryGetComponent<RigidBodyComponent>(m_Viewport.GetSelection()) == nullptr)
			return Fail("Entity has no rigid body");
		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		m_Scene.SetLinearVelocity(m_Viewport.GetSelection(), velocity);
		return CommitEdit(before);
	}

	bool EditorSession::SetAngularVelocity(Vector3 velocity)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		if (!Finite(velocity))
			return Fail("Angular velocity is not finite");
		if (m_Scene.TryGetComponent<RigidBodyComponent>(m_Viewport.GetSelection()) == nullptr)
			return Fail("Entity has no rigid body");
		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		m_Scene.SetAngularVelocity(m_Viewport.GetSelection(), velocity);
		return CommitEdit(before);
	}

	bool EditorSession::SetBoxCollider(BoxColliderComponent collider)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		m_Scene.SetBoxCollider(m_Viewport.GetSelection(), std::move(collider));
		return CommitEdit(before);
	}

	bool EditorSession::SetSphereCollider(SphereColliderComponent collider)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		m_Scene.SetSphereCollider(m_Viewport.GetSelection(), std::move(collider));
		return CommitEdit(before);
	}

	bool EditorSession::SetCapsuleCollider(CapsuleColliderComponent collider)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		m_Scene.SetCapsuleCollider(m_Viewport.GetSelection(), std::move(collider));
		return CommitEdit(before);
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

		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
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
		return CommitEdit(before);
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

		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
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
		return CommitEdit(before);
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

		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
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
		return CommitEdit(before);
	}

	bool EditorSession::RemoveRigidBody()
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		m_Scene.RemoveComponent<RigidBodyComponent>(m_Viewport.GetSelection());
		return CommitEdit(before);
	}

	bool EditorSession::RemoveColliders()
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		const Entity entity = m_Viewport.GetSelection();
		m_Scene.RemoveComponent<BoxColliderComponent>(entity);
		m_Scene.RemoveComponent<SphereColliderComponent>(entity);
		m_Scene.RemoveComponent<CapsuleColliderComponent>(entity);
		return CommitEdit(before);
	}

	bool EditorSession::SetScript(std::string source, std::optional<std::string> name)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;

		const Entity entity = m_Viewport.GetSelection();
		if (!name.has_value())
		{
			if (const ScriptComponent* existing = m_Scene.TryGetComponent<ScriptComponent>(entity))
				name = existing->Name;
		}
		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		m_Scene.SetScript(entity, std::move(source));
		if (ScriptComponent* script = m_Scene.TryGetComponent<ScriptComponent>(entity))
			script->Name = name.value_or("");
		return CommitEdit(before);
	}

	bool EditorSession::SetScriptFile(const std::filesystem::path& path)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;

		const std::filesystem::path resolved = ResolveAsset(path);
		if (resolved.empty())
			return Fail("Script file is missing");

		std::string source;
		std::string error;
		if (!ReadText(resolved, source, error))
			return Fail(std::move(error));
		if (source.empty())
			return Fail("Script file is empty");

		const Entity entity = m_Viewport.GetSelection();
		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		m_Scene.SetScript(entity, std::move(source));
		if (ScriptComponent* script = m_Scene.TryGetComponent<ScriptComponent>(entity))
			script->Name = AssetReference(resolved);
		return CommitEdit(before);
	}

	bool EditorSession::AssignAsset(const std::filesystem::path& path)
	{
		if (!RequireEdit())
			return false;

		const std::filesystem::path resolved = ResolveAsset(path);
		if (resolved.empty())
			return Fail("Asset file is missing");

		const std::string extension = resolved.extension().string();
		if (extension == ".gltf" || extension == ".glb")
		{
			if (!RequireSelection())
				return false;
			return SetMesh(AssetReference(resolved));
		}
		if (extension == ".lua")
		{
			if (!RequireSelection())
				return false;
			return SetScriptFile(resolved);
		}
		if (extension == ".hdr" || extension == ".HDR")
			return SetEnvironment(AssetReference(resolved));
		if (extension == ".wav" || extension == ".WAV" || extension == ".mp3" || extension == ".MP3" ||
			extension == ".ogg" || extension == ".OGG" || extension == ".flac" || extension == ".FLAC")
		{
			if (!RequireSelection())
				return false;
			SoundComponent sound;
			sound.AssetPath = AssetReference(resolved);
			return SetSound(std::move(sound));
		}
		return Fail("Asset is not a mesh, a script, an environment, or a sound");
	}

	std::string EditorSession::ImportMesh(const std::filesystem::path& source)
	{
		if (m_Playing)
		{
			Fail("The editor is in play");
			return {};
		}

		std::error_code errorCode;
		if (!std::filesystem::is_regular_file(source, errorCode))
		{
			Fail("Mesh file is missing");
			return {};
		}

		const std::string extension = source.extension().string();
		if (extension != ".gltf" && extension != ".glb")
		{
			Fail("Import expects a glTF or GLB file");
			return {};
		}

		std::filesystem::path destination = m_AssetRoot / source.filename();
		if (std::filesystem::exists(destination, errorCode))
		{
			std::error_code same;
			if (!std::filesystem::equivalent(source, destination, same))
			{
				const std::string stem = source.stem().string();
				const std::string suffix = source.extension().string();
				for (int index = 2; index < 1000; ++index)
				{
					const std::filesystem::path candidate = m_AssetRoot / (stem + " " + std::to_string(index) + suffix);
					if (!std::filesystem::exists(candidate, errorCode))
					{
						destination = candidate;
						break;
					}
				}
			}
		}

		std::string copyError;
		if (!CopyFileTo(source, destination, copyError))
		{
			Fail(copyError.empty() ? "Mesh file could not be copied" : copyError);
			return {};
		}

		if (extension == ".gltf")
		{
			std::string json;
			std::string readError;
			if (!ReadText(source, json, readError))
			{
				Fail(readError);
				return {};
			}

			std::vector<std::string> uris;
			CollectRelativeUris(json, uris);
			for (const std::string& uri : uris)
			{
				const std::filesystem::path from = source.parent_path() / uri;
				const std::filesystem::path to = destination.parent_path() / uri;
				if (!std::filesystem::is_regular_file(from, errorCode))
					continue;
				if (!CopyFileTo(from, to, copyError))
				{
					Fail(copyError.empty() ? "Mesh dependency could not be copied" : copyError);
					return {};
				}
			}
		}

		Succeed();
		return AssetReference(destination);
	}

	bool EditorSession::SetSound(SoundComponent sound)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		if (!std::isfinite(sound.Volume) || sound.Volume < 0.0f || sound.Volume > 1.0f)
			return Fail("Sound volume must be from 0 to 1");

		const Entity entity = m_Viewport.GetSelection();
		if (sound.AssetPath.empty())
		{
			const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
			m_Scene.RemoveComponent<SoundComponent>(entity);
			return CommitEdit(before);
		}

		const std::filesystem::path resolved = ResolveAsset(sound.AssetPath);
		if (resolved.empty())
			return Fail("Sound file is missing");

		std::string decodeError;
		if (m_Sounds.Load(resolved, decodeError) == nullptr)
			return Fail(decodeError.empty() ? "Sound file could not be decoded" : decodeError);

		sound.AssetPath = AssetReference(resolved);
		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		m_Scene.AddComponent(entity, std::move(sound));
		return CommitEdit(before);
	}

	bool EditorSession::RemoveSound()
	{
		if (!RequireEdit() || !RequireSelection())
			return false;

		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		m_Scene.RemoveComponent<SoundComponent>(m_Viewport.GetSelection());
		return CommitEdit(before);
	}

	std::string EditorSession::ImportSound(const std::filesystem::path& source)
	{
		if (m_Playing)
		{
			Fail("The editor is in play");
			return {};
		}

		std::error_code errorCode;
		if (!std::filesystem::is_regular_file(source, errorCode))
		{
			Fail("Sound file is missing");
			return {};
		}

		const std::string extension = source.extension().string();
		if (extension != ".wav" && extension != ".WAV" && extension != ".mp3" && extension != ".MP3" &&
			extension != ".ogg" && extension != ".OGG" && extension != ".flac" && extension != ".FLAC")
		{
			Fail("Import expects a wav, mp3, ogg, or flac file");
			return {};
		}

		std::filesystem::path destination = m_AssetRoot / source.filename();
		if (std::filesystem::exists(destination, errorCode))
		{
			std::error_code same;
			if (!std::filesystem::equivalent(source, destination, same))
			{
				const std::string stem = source.stem().string();
				const std::string suffix = source.extension().string();
				for (int index = 2; index < 1000; ++index)
				{
					const std::filesystem::path candidate = m_AssetRoot / (stem + " " + std::to_string(index) + suffix);
					if (!std::filesystem::exists(candidate, errorCode))
					{
						destination = candidate;
						break;
					}
				}
			}
		}

		std::string copyError;
		if (!CopyFileTo(source, destination, copyError))
		{
			Fail(copyError.empty() ? "Sound file could not be copied" : copyError);
			return {};
		}

		const std::string stored = AssetReference(destination);
		if (!PlaceSound(stored))
			return {};
		return stored;
	}

	Entity EditorSession::PlaceSound(const std::filesystem::path& path)
	{
		if (!RequireEdit())
			return {};

		const std::filesystem::path resolved = ResolveAsset(path);
		if (resolved.empty())
		{
			Fail("Sound file is missing");
			return {};
		}

		std::string decodeError;
		if (m_Sounds.Load(resolved, decodeError) == nullptr)
		{
			Fail(decodeError.empty() ? "Sound file could not be decoded" : decodeError);
			return {};
		}

		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		const Entity entity = m_Scene.CreateEntity(AvailableTag(resolved.stem().string()));
		if (!entity)
		{
			Fail(m_Scene.GetLastScriptError().empty() ? "Entity was not created" : m_Scene.GetLastScriptError());
			return {};
		}

		SoundComponent sound;
		sound.AssetPath = AssetReference(resolved);
		m_Scene.AddComponent(entity, std::move(sound));
		m_Viewport.Select(entity);
		return CommitEdit(before) ? entity : Entity{};
	}

	std::vector<PlaySound> EditorSession::CollectPlaySounds(std::string& error)
	{
		return Tension::CollectPlaySounds(m_Scene, m_Sounds, m_AssetRoot, error);
	}

	Entity EditorSession::PlaceMesh(const std::filesystem::path& path)
	{
		if (!RequireEdit())
			return {};

		const std::filesystem::path resolved = ResolveAsset(path);
		if (resolved.empty())
		{
			Fail("Mesh file is missing");
			return {};
		}

		std::string importError;
		if (m_Meshes.Load(resolved, importError) == nullptr)
		{
			Fail(importError.empty() ? "Mesh import failed" : importError);
			return {};
		}

		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		const Entity entity = m_Scene.CreateEntity(AvailableTag(resolved.stem().string()));
		if (!entity)
		{
			Fail(m_Scene.GetLastScriptError().empty() ? "Entity was not created" : m_Scene.GetLastScriptError());
			return {};
		}

		m_Scene.SetTranslation(entity, m_Viewport.GetPivot());
		MeshComponent mesh;
		mesh.AssetPath = AssetReference(resolved);
		m_Scene.AddComponent(entity, std::move(mesh));
		m_Viewport.Select(entity);
		return CommitEdit(before) ? entity : Entity{};
	}

	Entity EditorSession::PlaceScript(const std::filesystem::path& path)
	{
		if (!RequireEdit())
			return {};

		const std::filesystem::path resolved = ResolveAsset(path);
		if (resolved.empty())
		{
			Fail("Script file is missing");
			return {};
		}

		std::string source;
		std::string error;
		if (!ReadText(resolved, source, error))
		{
			Fail(std::move(error));
			return {};
		}
		if (source.empty())
		{
			Fail("Script file is empty");
			return {};
		}

		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		const Entity entity = m_Scene.CreateEntity(AvailableTag(resolved.stem().string()));
		if (!entity)
		{
			Fail(m_Scene.GetLastScriptError().empty() ? "Entity was not created" : m_Scene.GetLastScriptError());
			return {};
		}

		m_Scene.SetTranslation(entity, m_Viewport.GetPivot());
		m_Scene.SetScript(entity, std::move(source));
		if (ScriptComponent* script = m_Scene.TryGetComponent<ScriptComponent>(entity))
			script->Name = AssetReference(resolved);
		m_Viewport.Select(entity);
		return CommitEdit(before) ? entity : Entity{};
	}

	bool EditorSession::SetScriptName(std::string name)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;

		ScriptComponent* script = m_Scene.TryGetComponent<ScriptComponent>(m_Viewport.GetSelection());
		if (script == nullptr)
			return Fail("Entity has no script");

		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		script->Name = std::move(name);
		return CommitEdit(before);
	}

	bool EditorSession::RemoveScript()
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		m_Scene.RemoveComponent<ScriptComponent>(m_Viewport.GetSelection());
		return CommitEdit(before);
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

	bool EditorSession::SetPrimitive(PrimitiveComponent primitive)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		if (!Finite(primitive.Size))
			return Fail("Primitive size is not finite");

		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		const Entity entity = m_Viewport.GetSelection();
		m_Scene.AddComponent(entity, primitive);
		MatchShapeCollider(entity, primitive, false);
		return CommitEdit(before);
	}

	void EditorSession::MatchShapeCollider(Entity entity, const PrimitiveComponent& primitive, bool create)
	{
		const auto extent = [](float value) { return std::max(std::abs(value) * 0.5f, 1.0e-3f); };
		const bool hasBox = m_Scene.HasComponent<BoxColliderComponent>(entity);
		const bool hasSphere = m_Scene.HasComponent<SphereColliderComponent>(entity);
		const BoxColliderComponent* box = m_Scene.TryGetComponent<BoxColliderComponent>(entity);
		const SphereColliderComponent* sphere = m_Scene.TryGetComponent<SphereColliderComponent>(entity);

		if (primitive.Shape == PrimitiveShape::Sphere)
		{
			if (!hasSphere && !create && !hasBox)
				return;

			SphereColliderComponent updated;
			if (sphere != nullptr)
				updated = *sphere;
			else if (box != nullptr)
			{
				updated.Friction = box->Friction;
				updated.Restitution = box->Restitution;
				updated.IsTrigger = box->IsTrigger;
				m_Scene.RemoveComponent<BoxColliderComponent>(entity);
			}
			updated.Radius = extent(primitive.Size.x);
			m_Scene.SetSphereCollider(entity, updated);
			return;
		}

		if (!hasBox && !create && !hasSphere)
			return;

		BoxColliderComponent updated;
		if (box != nullptr)
			updated = *box;
		else if (sphere != nullptr)
		{
			updated.Friction = sphere->Friction;
			updated.Restitution = sphere->Restitution;
			updated.IsTrigger = sphere->IsTrigger;
			m_Scene.RemoveComponent<SphereColliderComponent>(entity);
		}

		if (primitive.Shape == PrimitiveShape::Plane)
		{
			updated.HalfExtents.x = extent(primitive.Size.x);
			updated.HalfExtents.z = extent(primitive.Size.z);
			if (create || sphere != nullptr)
			{
				updated.HalfExtents.y = 0.05f;
				updated.Offset = Vector3(0.0f, -0.05f, 0.0f);
			}
		}
		else
		{
			updated.HalfExtents = Vector3(extent(primitive.Size.x), extent(primitive.Size.y), extent(primitive.Size.z));
		}
		m_Scene.SetBoxCollider(entity, updated);
	}

	bool EditorSession::SetMesh(std::string assetPath)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;

		const Entity entity = m_Viewport.GetSelection();
		if (assetPath.empty())
		{
			const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
			m_Scene.RemoveComponent<MeshComponent>(entity);
			return CommitEdit(before);
		}

		const std::filesystem::path resolved = ResolveAsset(assetPath);
		if (resolved.empty())
			return Fail("Mesh file is missing");

		std::string importError;
		if (m_Meshes.Load(resolved, importError) == nullptr)
			return Fail(importError.empty() ? "Mesh import failed" : importError);

		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		MeshComponent mesh;
		mesh.AssetPath = std::move(assetPath);
		m_Scene.AddComponent(entity, std::move(mesh));
		return CommitEdit(before);
	}

	bool EditorSession::RemoveMesh()
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		m_Scene.RemoveComponent<MeshComponent>(m_Viewport.GetSelection());
		return CommitEdit(before);
	}

	bool EditorSession::SetCamera(CameraComponent camera)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		if (!(camera.FieldOfView > 0.0f) || camera.FieldOfView >= Pi || !(camera.NearPlane > 0.0f) ||
			!(camera.FarPlane > camera.NearPlane) || !std::isfinite(camera.FieldOfView) ||
			!std::isfinite(camera.NearPlane) || !std::isfinite(camera.FarPlane))
			return Fail("Camera settings are invalid");

		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		const Entity entity = m_Viewport.GetSelection();
		if (camera.Primary)
		{
			for (const Entity other : m_Scene.GetEntities())
			{
				if (other == entity)
					continue;
				if (CameraComponent* existing = m_Scene.TryGetComponent<CameraComponent>(other))
					existing->Primary = false;
			}
		}
		m_Scene.AddComponent(entity, camera);
		return CommitEdit(before);
	}

	bool EditorSession::SetLight(DirectionalLightComponent light)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		if (!Finite(light.Color) || !Finite(light.Intensity) || light.Intensity < 0.0f)
			return Fail("Light value is not finite");

		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		m_Scene.AddComponent(m_Viewport.GetSelection(), std::move(light));
		return CommitEdit(before);
	}

	bool EditorSession::SetPointLight(PointLightComponent light)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		if (!Finite(light.Color) || !Finite(light.Intensity) || !Finite(light.Range) || light.Intensity < 0.0f ||
			light.Range <= 0.0f)
			return Fail("Point light needs a finite color, a non-negative intensity, and a positive range");

		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		m_Scene.AddComponent(m_Viewport.GetSelection(), std::move(light));
		return CommitEdit(before);
	}

	bool EditorSession::SetSpotLight(SpotLightComponent light)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		if (!Finite(light.Color) || !Finite(light.Intensity) || !Finite(light.Range) || !Finite(light.InnerAngle) ||
			!Finite(light.OuterAngle) || light.Intensity < 0.0f || light.Range <= 0.0f || light.OuterAngle <= 0.0f)
			return Fail("Spot light needs a finite color, a non-negative intensity, a positive range, and a cone");

		light.OuterAngle = std::min(light.OuterAngle, Pi * 0.5f);
		light.InnerAngle = std::clamp(light.InnerAngle, 0.0f, light.OuterAngle);
		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		m_Scene.AddComponent(m_Viewport.GetSelection(), std::move(light));
		return CommitEdit(before);
	}

	bool EditorSession::RemoveComponentByName(std::string_view typeName)
	{
		if (!RequireEdit() || !RequireSelection())
			return false;

		const Entity entity = m_Viewport.GetSelection();
		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		const auto remove = [&]<typename T>(T*) -> bool
		{
			if (!m_Scene.HasComponent<T>(entity))
				return false;
			m_Scene.RemoveComponent<T>(entity);
			return true;
		};

		bool removed = false;
		if (typeName == RigidBodyComponent::TypeName)
			removed = remove(static_cast<RigidBodyComponent*>(nullptr));
		else if (typeName == "Collider")
		{
			removed = remove(static_cast<BoxColliderComponent*>(nullptr));
			removed = remove(static_cast<SphereColliderComponent*>(nullptr)) || removed;
			removed = remove(static_cast<CapsuleColliderComponent*>(nullptr)) || removed;
		}
		else if (typeName == BoxColliderComponent::TypeName)
			removed = remove(static_cast<BoxColliderComponent*>(nullptr));
		else if (typeName == SphereColliderComponent::TypeName)
			removed = remove(static_cast<SphereColliderComponent*>(nullptr));
		else if (typeName == CapsuleColliderComponent::TypeName)
			removed = remove(static_cast<CapsuleColliderComponent*>(nullptr));
		else if (typeName == ScriptComponent::TypeName)
			removed = remove(static_cast<ScriptComponent*>(nullptr));
		else if (typeName == PrimitiveComponent::TypeName)
			removed = remove(static_cast<PrimitiveComponent*>(nullptr));
		else if (typeName == MeshComponent::TypeName)
			removed = remove(static_cast<MeshComponent*>(nullptr));
		else if (typeName == SoundComponent::TypeName)
			removed = remove(static_cast<SoundComponent*>(nullptr));
		else if (typeName == CameraComponent::TypeName)
			removed = remove(static_cast<CameraComponent*>(nullptr));
		else if (typeName == DirectionalLightComponent::TypeName)
			removed = remove(static_cast<DirectionalLightComponent*>(nullptr));
		else if (typeName == PointLightComponent::TypeName)
			removed = remove(static_cast<PointLightComponent*>(nullptr));
		else if (typeName == SpotLightComponent::TypeName)
			removed = remove(static_cast<SpotLightComponent*>(nullptr));
		else if (typeName == MaterialComponent::TypeName)
			removed = remove(static_cast<MaterialComponent*>(nullptr));
		else
			return Fail("Unknown component " + std::string(typeName));

		if (!removed)
			return Fail("The selection has no " + std::string(typeName) + " component");
		return CommitEdit(before);
	}

	bool EditorSession::SetSettings(const SceneSettings& settings)
	{
		if (!RequireEdit())
			return false;
		if (!Finite(settings.Exposure) || settings.Exposure < 0.0f || !Finite(settings.EnvironmentIntensity) ||
			settings.EnvironmentIntensity < 0.0f || !Finite(settings.EnvironmentRotation) ||
			!Finite(settings.BackgroundColor) || !Finite(settings.ShadowDistance) || settings.ShadowDistance < 1.0f ||
			!Finite(settings.ShadowSoftness) || settings.ShadowSoftness < 0.0f || !Finite(settings.BloomStrength) ||
			settings.BloomStrength < 0.0f || !Finite(settings.AmbientOcclusionRadius) ||
			settings.AmbientOcclusionRadius <= 0.0f || !Finite(settings.AmbientOcclusionIntensity) ||
			settings.AmbientOcclusionIntensity < 0.0f || !Finite(settings.Vignette) || settings.Vignette < 0.0f)
			return Fail("Scene settings are out of range");

		if (settings.Environment != m_Scene.GetSettings().Environment && !settings.Environment.empty())
		{
			const std::filesystem::path resolved = ResolveAsset(settings.Environment);
			if (resolved.empty())
				return Fail("Environment file is missing");
		}

		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		m_Scene.SetSettings(settings);
		return CommitEdit(before);
	}

	int EditorSession::ReloadScriptFiles()
	{
		int changed = 0;
		for (const Entity entity : m_Scene.GetEntities())
		{
			ScriptComponent* script = m_Scene.TryGetComponent<ScriptComponent>(entity);
			if (script == nullptr || script->Name.empty())
				continue;
			const std::filesystem::path name(script->Name);
			if (name.extension() != ".lua")
				continue;
			const std::filesystem::path resolved = ResolveAsset(name);
			if (resolved.empty())
				continue;

			std::string source;
			std::string error;
			if (!ReadText(resolved, source, error) || source.empty() || source == script->Source)
				continue;

			const std::string scriptName = script->Name;
			m_Scene.SetScript(entity, std::move(source));
			if (ScriptComponent* updated = m_Scene.TryGetComponent<ScriptComponent>(entity))
				updated->Name = scriptName;
			++changed;
		}
		if (changed > 0)
			m_Dirty = true;
		return changed;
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
		if (!Finite(material.UvScale) || material.UvScale <= 0.0f)
			return Fail("Material UV scale must be positive");
		if (!material.BaseColorTexture.empty())
		{
			const std::filesystem::path resolved = ResolveAsset(material.BaseColorTexture);
			if (resolved.empty())
				return Fail("Texture file is missing");
			std::string textureError;
			if (m_Textures.Load(resolved, textureError) == nullptr)
				return Fail(textureError);
			material.BaseColorTexture = AssetReference(resolved);
		}
		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		m_Scene.AddComponent(m_Viewport.GetSelection(), std::move(material));
		return CommitEdit(before);
	}

	bool EditorSession::RemoveMaterial()
	{
		if (!RequireEdit() || !RequireSelection())
			return false;
		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		m_Scene.RemoveComponent<MaterialComponent>(m_Viewport.GetSelection());
		return CommitEdit(before);
	}

	bool EditorSession::SetGravity(Vector3 gravity)
	{
		if (!RequireEdit())
			return false;
		if (!Finite(gravity))
			return Fail("Gravity is not finite");
		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		m_Scene.SetGravity(gravity);
		return CommitEdit(before);
	}

	bool EditorSession::SetEnvironment(std::string path)
	{
		if (!RequireEdit())
			return false;

		SceneSettings lighting = m_Scene.GetSettings();
		if (path.empty())
		{
			const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
			lighting.Environment.clear();
			m_Scene.SetSettings(lighting);
			return CommitEdit(before);
		}

		const std::filesystem::path resolved = ResolveAsset(path);
		if (resolved.empty())
			return Fail("Environment file is missing");

		std::string loadError;
		if (m_Environments.Load(resolved, loadError) == nullptr)
			return Fail(loadError.empty() ? "Environment could not be decoded" : loadError);

		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		lighting.Environment = AssetReference(resolved);
		m_Scene.SetSettings(lighting);
		return CommitEdit(before);
	}

	bool EditorSession::SetExposure(float exposure)
	{
		if (!RequireEdit())
			return false;
		if (!std::isfinite(exposure) || exposure < 0.0f)
			return Fail("Exposure must be zero or positive");

		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		SceneSettings lighting = m_Scene.GetSettings();
		lighting.Exposure = exposure;
		m_Scene.SetSettings(lighting);
		return CommitEdit(before);
	}

	std::string EditorSession::ImportEnvironment(const std::filesystem::path& source)
	{
		if (m_Playing)
		{
			Fail("The editor is in play");
			return {};
		}

		std::error_code errorCode;
		if (!std::filesystem::is_regular_file(source, errorCode))
		{
			Fail("Environment file is missing");
			return {};
		}

		const std::string extension = source.extension().string();
		if (extension != ".hdr" && extension != ".HDR")
		{
			Fail("Import expects a Radiance HDR file");
			return {};
		}

		std::filesystem::path destination = m_AssetRoot / source.filename();
		if (std::filesystem::exists(destination, errorCode))
		{
			std::error_code same;
			if (!std::filesystem::equivalent(source, destination, same))
			{
				const std::string stem = source.stem().string();
				const std::string suffix = source.extension().string();
				for (int index = 2; index < 1000; ++index)
				{
					const std::filesystem::path candidate = m_AssetRoot / (stem + " " + std::to_string(index) + suffix);
					if (!std::filesystem::exists(candidate, errorCode))
					{
						destination = candidate;
						break;
					}
				}
			}
		}

		std::string copyError;
		if (!CopyFileTo(source, destination, copyError))
		{
			Fail(copyError.empty() ? "Environment file could not be copied" : copyError);
			return {};
		}

		const std::string stored = AssetReference(destination);
		if (!SetEnvironment(stored))
			return {};
		return stored;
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
		RememberSaved();
		m_Dirty = false;
		return Succeed();
	}

	bool EditorSession::NewScene()
	{
		if (!RequireEdit())
			return false;

		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		if (!m_Scene.Clear())
			return Fail(m_Scene.GetLastScriptError().empty() ? "Scene was not cleared" : m_Scene.GetLastScriptError());

		m_Viewport.ClearSelection();
		m_ScenePath.clear();
		RememberSaved();
		return CommitEdit(before);
	}

	bool EditorSession::Load(const std::filesystem::path& path)
	{
		if (!RequireEdit())
			return false;

		const std::optional<EditorSnapshot> before = TakeUndoSnapshot();
		const SceneDocumentResult loaded = SceneDocument::Load(m_Scene, path);
		if (!loaded.Ok)
			return Fail(loaded.Error.empty() ? "Scene was not loaded" : loaded.Error);

		m_Viewport.ClearSelection();
		SetAssetRoot(path.parent_path());
		m_ScenePath = path;
		RememberSaved();
		return CommitEdit(before);
	}

	bool EditorSession::EnterPlay()
	{
		if (m_Playing)
			return Fail("The editor is already in play");

		ReloadScriptFiles();
		std::string text;
		const SceneDocumentResult written = SceneDocument::Write(m_Scene, text);
		if (!written.Ok)
			return Fail(written.Error.empty() ? "Play snapshot failed" : written.Error);

		RememberSelection();
		m_PlaySnapshot = std::move(text);
		m_Playing = true;
		m_Paused = false;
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
		m_Paused = false;
		m_PlaySnapshot.clear();
		m_Scene.SetInput(nullptr);
		m_Viewport.ClearPlayCamera();
		RestoreSelection();
		return Succeed();
	}

	void EditorSession::SetPaused(bool paused)
	{
		m_Paused = m_Playing && paused;
	}

	void EditorSession::SetPlayInput(const InputState* input, Vector2 viewSize)
	{
		m_Scene.SetInput(input);
		m_Scene.SetViewSize(viewSize);
	}

	std::vector<SoundRequest> EditorSession::TakePlaySounds()
	{
		return m_Scene.TakeSoundRequests();
	}

	bool EditorSession::HandleSceneRequest()
	{
		const std::optional<std::string> request = m_Scene.TakeSceneRequest();
		if (!request.has_value())
			return false;

		// Loading another scene during play replaces the play state only. Stop still restores the
		// scene that was open when play began.
		const std::filesystem::path resolved = ResolveAsset(*request);
		if (resolved.empty())
		{
			TN_ERROR("LoadScene: {} was not found", *request);
			return false;
		}
		const SceneDocumentResult loaded = SceneDocument::Load(m_Scene, resolved);
		if (!loaded.Ok)
		{
			TN_ERROR("LoadScene: {}", loaded.Error);
			return false;
		}
		m_Viewport.ClearSelection();
		return true;
	}

	void EditorSession::Tick(Timestep timestep)
	{
		if (!m_Playing || m_Paused)
			return;

		m_Scene.OnUpdate(timestep);
		HandleSceneRequest();
		if (m_Scene.IsQuitRequested())
		{
			TN_INFO("A script called Quit. The editor stops play instead of closing.");
			StopPlay();
		}
	}

	bool EditorSession::StepPlay(float seconds)
	{
		if (!m_Playing)
			return Fail("The editor is not in play");
		if (!Finite(seconds) || seconds < 0.0f)
			return Fail("Tick seconds must be zero or positive");
		m_Scene.OnUpdate(Timestep(seconds));
		HandleSceneRequest();
		return Succeed();
	}

	void EditorSession::SyncPlayCamera()
	{
		if (!m_Playing)
		{
			m_Viewport.ClearPlayCamera();
			return;
		}

		const float height = static_cast<float>(m_Viewport.GetHeight());
		const float aspect = height <= 0.0f ? 1.0f : static_cast<float>(m_Viewport.GetWidth()) / height;
		Camera camera;
		if (MakePlayCamera(m_Scene, aspect, camera))
			m_Viewport.SetPlayCamera(camera);
		else
			m_Viewport.ClearPlayCamera();
	}

	bool EditorSession::PickAt(float x, float y)
	{
		SyncPlayCamera();
		const std::optional<Entity> picked = m_Viewport.Pick(m_Scene, m_Meshes, m_Viewport.RayAt(x, y));
		if (picked.has_value())
			m_Viewport.Select(*picked);
		else
			m_Viewport.ClearSelection();
		m_LastError.clear();
		return picked.has_value();
	}

	RenderScene EditorSession::BuildRenderScene(std::string& error)
	{
		SyncPlayCamera();
		SceneAssets assets;
		assets.Meshes = &m_Meshes;
		assets.Textures = &m_Textures;
		assets.Environments = &m_Environments;
		assets.AssetRoot = m_AssetRoot;
		const Entity highlight = m_Playing ? Entity{} : m_Viewport.GetSelection();
		RenderScene scene = ::Tension::BuildRenderScene(m_Scene, assets, m_Viewport.GetViewCamera(), highlight, error);
		scene.ShowGrid = !m_Playing;
		return scene;
	}

	bool EditorSession::ExportRuntime(const std::filesystem::path& directory,
									  const std::filesystem::path& runtimeExecutable, const GameConfig& config)
	{
		if (!RequireEdit())
			return false;
		if (m_ScenePath.empty())
			return Fail("Save the scene before exporting");
		if (m_Dirty && !Save(m_ScenePath))
			return false;

		GameExportRequest request;
		request.ProjectDirectory = m_AssetRoot;
		request.StartScene = m_ScenePath;
		request.OutputDirectory = directory;
		request.RuntimeExecutable = runtimeExecutable;
		request.Config = config;
		const GameExportResult exported = ExportGame(request);
		if (!exported.Ok)
			return Fail(exported.Error.empty() ? "Export failed" : exported.Error);
		TN_INFO("Exported {} files to {}", exported.FilesCopied, exported.Executable.generic_string());
		return Succeed();
	}

} // namespace Tension::Editor
