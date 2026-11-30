#pragma once

#include "Tension/Renderer/Camera.h"
#include "Tension/Renderer/EnvironmentLibrary.h"
#include "Tension/Renderer/MeshLibrary.h"
#include "Tension/Renderer/PbrBrdf.h"
#include "Tension/Renderer/RenderWorld.h"
#include "Tension/Scene/Scene.h"

#include <cstdint>
#include <filesystem>
#include <string>

namespace Tension
{

	// Fills camera from the primary camera component, or the first camera when none is primary.
	// Prefabs are skipped. aspect is width divided by height. Returns false when no valid camera exists.
	bool MakePlayCamera(const Scene& scene, float aspect, Camera& camera);

	// The first directional light, aimed along that entity's local -Z.
	// A scene with no light uses the default sun direction (-0.3, -1, -0.2).
	DirectionalLight SceneDirectionalLight(const Scene& scene);

	// The view used when a scene has no camera component.
	Camera DefaultSceneCamera(float aspect);

	// Instances, camera, sun, image-based light, soft shadows, SSAO, and ACES tonemapping for one frame.
	// Relative mesh and environment paths resolve from assetRoot.
	// A missing mesh or environment is reported in error and that part is skipped. Other instances are still returned.
	// An empty environment path leaves RenderWorld::Environment null so the renderer uses its neutral light.
	RenderWorld BuildSceneFrame(const Scene& scene, MeshLibrary& meshes, EnvironmentLibrary& environments,
								const Camera& camera, std::uint32_t width, std::uint32_t height,
								const std::filesystem::path& assetRoot, std::string& error);

} // namespace Tension
