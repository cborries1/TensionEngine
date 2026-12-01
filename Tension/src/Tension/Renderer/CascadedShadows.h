#pragma once

#include "Tension/Math/Math.h"

#include <array>
#include <cstdint>

namespace Tension
{

	struct ShadowSettings
	{
		static constexpr int CascadeCount = 4;

		std::uint32_t Resolution = 2048;
		// Shadows end this far from the camera, in world units.
		float MaxDistance = 80.0f;
		// 0 splits the range evenly, 1 splits it logarithmically.
		float SplitLambda = 0.8f;
		// Casters this far behind a cascade, along the light, still cast into it.
		float CasterDistance = 100.0f;
		float DepthBias = 0.0005f;
		// Normal offset in shadow texels.
		float NormalBias = 1.5f;
		// Poisson filter radius in shadow texels. Larger is softer.
		float Softness = 2.0f;
	};

	struct ShadowCascade
	{
		Mat4 ViewProjection{1.0f};
		float SplitFar = 0.0f;
		float TexelWorldSize = 0.0f;
	};

	using ShadowCascades = std::array<ShadowCascade, ShadowSettings::CascadeCount>;

	// Splits the camera frustum from nearPlane to min(farPlane, MaxDistance) and fits an
	// orthographic light projection around each slice. Each projection is sized by the slice's
	// bounding sphere and snapped to whole shadow texels, so shadows do not shimmer as the
	// camera turns or moves. lightDirection is the direction the light travels.
	ShadowCascades ComputeShadowCascades(const Mat4& cameraView, float fovY, float aspect, float nearPlane,
										 float farPlane, Vector3 lightDirection, const ShadowSettings& settings);

} // namespace Tension
