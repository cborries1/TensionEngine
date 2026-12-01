#pragma once

#include "EditorViewport.h"

#include "Tension/Audio/SoundLibrary.h"
#include "Tension/Core/GameConfig.h"
#include "Tension/Core/Timestep.h"
#include "Tension/Renderer/Bounds.h"
#include "Tension/Renderer/EnvironmentLibrary.h"
#include "Tension/Renderer/RenderScene.h"
#include "Tension/Renderer/TextureLibrary.h"
#include "Tension/Scene/Components.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Tension::Editor
{

	// Authoring session shared by the command file and the graphical editor.
	// Play runs Scene::OnUpdate. Stop restores the scene from the moment play began.
	// Editing commands fail while play is active. The camera can still move.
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
		bool IsPaused() const
		{
			return m_Paused;
		}
		// A paused play session keeps its state and does not update until resumed or stepped.
		void SetPaused(bool paused);

		MeshLibrary& GetMeshes()
		{
			return m_Meshes;
		}
		TextureLibrary& GetTextures()
		{
			return m_Textures;
		}
		EnvironmentLibrary& GetEnvironments()
		{
			return m_Environments;
		}
		SoundLibrary& GetSounds()
		{
			return m_Sounds;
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
		Entity CreateShape(PrimitiveShape shape);
		Entity CreateCamera();
		Entity CreateLight();
		Entity CreatePointLight();
		Entity CreateSpotLight();
		Entity CreatePrefab(std::string name);
		Entity DuplicateSelection();
		bool Select(Entity entity);
		bool SelectByTag(std::string_view tag);
		bool SelectPrefab(std::string_view name);
		bool DestroySelection();

		bool SetTag(std::string tag);
		bool SetTransform(Vector3 translation, Vector3 eulerRadians, Vector3 scale);
		bool SetTranslation(Vector3 translation);
		bool SetParent(Entity child, Entity parent);
		bool FrameSelection();
		Bounds SelectionBounds();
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
		// name replaces the script name when set. An empty optional keeps the current name.
		bool SetScript(std::string source, std::optional<std::string> name = std::nullopt);
		bool SetScriptName(std::string name);
		bool SetScriptFile(const std::filesystem::path& path);
		bool RemoveScript();
		// Assigns a .gltf, .glb, or .lua file to the selection. One unchanged assign is not an undo step.
		bool AssignAsset(const std::filesystem::path& path);
		// Copies a glTF or GLB and its relative files into the asset root.
		// Returns the stored project path, or empty when the import fails.
		std::string ImportMesh(const std::filesystem::path& source);
		Entity PlaceMesh(const std::filesystem::path& path);
		Entity PlaceScript(const std::filesystem::path& path);
		bool SetMesh(std::string assetPath);
		bool SetPrimitive(PrimitiveComponent primitive);
		bool RemoveMesh();
		bool SetCamera(CameraComponent camera);
		bool SetLight(DirectionalLightComponent light);
		bool SetPointLight(PointLightComponent light);
		bool SetSpotLight(SpotLightComponent light);
		// Removes a component from the selection by its TypeName, for example "PointLight".
		// "Collider" removes every collider. Transform cannot be removed.
		bool RemoveComponentByName(std::string_view typeName);
		bool SetSettings(const SceneSettings& settings);
		// Rereads every script whose name is a .lua file under the asset root. Returns how many changed.
		// Play calls this first, so edits saved in an external editor run without re-assigning the file.
		int ReloadScriptFiles();
		bool SetMaterial(MaterialComponent material);
		bool RemoveMaterial();
		bool SetGravity(Vector3 gravity);
		bool SetEnvironment(std::string path);
		bool SetExposure(float exposure);
		bool SetSound(SoundComponent sound);
		bool RemoveSound();
		// Copies a wav, mp3, ogg, or flac into the asset root and places it on a new entity.
		// Returns the stored project path, or empty when the import fails.
		std::string ImportSound(const std::filesystem::path& source);
		Entity PlaceSound(const std::filesystem::path& path);
		std::vector<PlaySound> CollectPlaySounds(std::string& error);
		// Copies a Radiance HDR into the asset root and uses it as the scene environment.
		// Returns the stored project path, or empty when the import fails.
		std::string ImportEnvironment(const std::filesystem::path& source);

		// Groups edits until EndCoalesce. A drag is one undo step.
		void BeginCoalesce();
		void EndCoalesce();
		bool Undo();
		bool Redo();
		bool CanUndo() const;
		bool CanRedo() const;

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

		// Sets the input scripts read and the size of the game view during play.
		void SetPlayInput(const InputState* input, Vector2 viewSize);
		// Sounds, quit requests, and scene requests from scripts since the last call.
		std::vector<SoundRequest> TakePlaySounds();

		// Selects the entity under a viewport pixel, or clears the selection. Works during play.
		bool PickAt(float x, float y);

		// The scene from the editor camera, or from the scene camera while playing.
		// The selection is outlined while editing.
		RenderScene BuildRenderScene(std::string& error);

		// Saves the scene, then exports the project as a standalone game. See ExportGame.
		bool ExportRuntime(const std::filesystem::path& directory, const std::filesystem::path& runtimeExecutable,
						   const GameConfig& config = {});

		std::filesystem::path ResolveAsset(const std::filesystem::path& path) const;

	private:
		struct EditorSnapshot
		{
			std::string Document;
			std::string SavedDocument;
			std::filesystem::path ScenePath;
			std::filesystem::path AssetRoot;
			std::string SelectionName;
			std::size_t SelectionMatch = 0;
			bool SelectionPrefab = false;
			bool HasSelection = false;
		};

		bool Fail(std::string error);
		bool Succeed();
		bool CommitEdit(std::optional<EditorSnapshot> before);
		std::optional<EditorSnapshot> TakeUndoSnapshot();
		bool FillSnapshot(EditorSnapshot& snapshot) const;
		bool RestoreSnapshot(const EditorSnapshot& snapshot);
		void PushUndo(EditorSnapshot snapshot);
		void RememberSaved();
		bool MatchesSaved() const;
		bool DocumentMatches(const EditorSnapshot& snapshot) const;
		// Resizes the collider that matches the shape. A new shape adds that collider.
		// Changing the shape replaces the previous shape collider and keeps its friction, restitution, and trigger.
		// A collider the user removed is left removed.
		void MatchShapeCollider(Entity entity, const PrimitiveComponent& primitive, bool create);
		std::string UniqueTag(std::string base) const;
		std::string AvailableTag(std::string base) const;
		std::string AssetReference(const std::filesystem::path& resolved) const;
		std::string UniquePrefabName(std::string base) const;
		void CopyAuthored(Entity source, Entity destination);
		bool RequireEdit();
		void SyncPlayCamera();
		bool RequireSelection();
		bool HandleSceneRequest();
		void RememberSelection();
		void RestoreSelection();

		Scene m_Scene;
		EditorViewport m_Viewport;
		MeshLibrary m_Meshes;
		TextureLibrary m_Textures;
		EnvironmentLibrary m_Environments;
		SoundLibrary m_Sounds;
		std::filesystem::path m_AssetRoot;
		std::filesystem::path m_ScenePath;
		std::string m_PlaySnapshot;
		std::string m_SelectionName;
		std::size_t m_SelectionMatch = 0;
		bool m_SelectionPrefab = false;
		bool m_HasPlaySelection = false;
		bool m_Playing = false;
		bool m_Paused = false;
		bool m_Dirty = false;
		std::string m_LastError;
		std::string m_SavedDocument;
		std::vector<EditorSnapshot> m_Undo;
		std::vector<EditorSnapshot> m_Redo;
		std::optional<EditorSnapshot> m_BatchBefore;
		int m_UndoBatch = 0;
		bool m_BatchChanged = false;
		bool m_Restoring = false;
	};

} // namespace Tension::Editor
