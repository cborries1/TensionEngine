#pragma once

#include "Tension/Renderer/Camera.h"
#include "Tension/Renderer/EnvironmentLibrary.h"
#include "Tension/Renderer/MeshLibrary.h"
#include "Tension/Renderer/RenderScene.h"
#include "Tension/Renderer/TextureLibrary.h"
#include "Tension/Scene/Scene.h"

#include <filesystem>
#include <string>

namespace Tension
{

	// Fills camera from the primary camera component, or the first camera when none is primary.
	// Prefabs are skipped. aspect is width divided by height. Returns false when no valid camera exists.
	bool MakePlayCamera(const Scene& scene, float aspect, Camera& camera);

	// The view used when a scene has no camera component.
	Camera DefaultSceneCamera(float aspect);

	RenderView ToRenderView(const Camera& camera);

	// The first directional light, aimed along that entity's local -Z. hasSun is false when the scene has none.
	RenderSun SceneSun(const Scene& scene, bool& hasSun);

	// Resolves a scene-relative asset path. Returns empty when the file does not exist.
	std::filesystem::path ResolveSceneAsset(const std::filesystem::path& path, const std::filesystem::path& assetRoot);

	// The assets a scene view loads from. Paths in components resolve from AssetRoot.
	struct SceneAssets
	{
		MeshLibrary* Meshes = nullptr;
		TextureLibrary* Textures = nullptr;
		EnvironmentLibrary* Environments = nullptr;
		std::filesystem::path AssetRoot;
	};

	// Everything the renderer needs to draw the scene from camera: meshes, primitives, materials,
	// lights, environment, shadows, and post-processing. Prefabs are not drawn.
	// selection, when valid, is drawn with the editor outline (with its descendants).
	// A missing asset is reported in error, and the rest of the scene is still returned.
	RenderScene BuildRenderScene(const Scene& scene, SceneAssets& assets, const Camera& camera, Entity selection,
								 std::string& error);

} // namespace Tension
