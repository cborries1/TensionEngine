#pragma once

#include "Tension/Renderer/Camera.h"
#include "Tension/Renderer/PbrBrdf.h"
#include "Tension/Scene/Scene.h"

namespace Tension
{

	// Fills camera from the primary camera component, or the first camera when none is primary.
	// Prefabs are skipped. aspect is width divided by height. Returns false when no valid camera exists.
	bool MakePlayCamera(const Scene& scene, float aspect, Camera& camera);

	// The first directional light, aimed along that entity's local -Z.
	// A scene with no light uses the default sun direction (-0.3, -1, -0.2).
	DirectionalLight SceneDirectionalLight(const Scene& scene);

} // namespace Tension
