#include "Tension/Renderer/CascadedShadows.h"

#include <algorithm>
#include <cmath>

namespace Tension
{

	ShadowCascades ComputeShadowCascades(const Mat4& cameraView, float fovY, float aspect, float nearPlane,
										 float farPlane, Vector3 lightDirection, const ShadowSettings& settings)
	{
		ShadowCascades cascades{};
		const float shadowFar = std::max(std::min(farPlane, settings.MaxDistance), nearPlane + 0.01f);
		const float lambda = std::clamp(settings.SplitLambda, 0.0f, 1.0f);
		const float resolution = static_cast<float>(std::max<std::uint32_t>(settings.Resolution, 1));

		Vector3 direction =
			glm::length(lightDirection) > 1.0e-6f ? glm::normalize(lightDirection) : Vector3(0.0f, -1.0f, 0.0f);
		const Vector3 up = std::abs(direction.y) > 0.99f ? Vector3(0.0f, 0.0f, 1.0f) : Vector3(0.0f, 1.0f, 0.0f);
		const Mat4 inverseView = glm::inverse(cameraView);
		const float tanHalfY = std::tan(fovY * 0.5f);
		const float tanHalfX = tanHalfY * aspect;

		float sliceNear = nearPlane;
		for (int index = 0; index < ShadowSettings::CascadeCount; ++index)
		{
			const float fraction = static_cast<float>(index + 1) / static_cast<float>(ShadowSettings::CascadeCount);
			const float logarithmic = nearPlane * std::pow(shadowFar / nearPlane, fraction);
			const float uniform = nearPlane + (shadowFar - nearPlane) * fraction;
			const float sliceFar = lambda * logarithmic + (1.0f - lambda) * uniform;

			// Bounding sphere of the slice in view space. The center lies on the view axis, which
			// keeps the radius independent of the camera's orientation.
			const float nearHalfDiagonal2 = (tanHalfX * tanHalfX + tanHalfY * tanHalfY) * sliceNear * sliceNear;
			const float farHalfDiagonal2 = (tanHalfX * tanHalfX + tanHalfY * tanHalfY) * sliceFar * sliceFar;
			float centerDepth = 0.5f * (sliceNear + sliceFar) +
								0.5f * (farHalfDiagonal2 - nearHalfDiagonal2) / std::max(sliceFar - sliceNear, 1.0e-4f);
			centerDepth = std::clamp(centerDepth, sliceNear, sliceFar);
			const float radius = std::sqrt(farHalfDiagonal2 + (sliceFar - centerDepth) * (sliceFar - centerDepth));
			const float roundedRadius = std::ceil(radius * 16.0f) / 16.0f;

			const Vector3 center = Vector3(inverseView * Vector4(0.0f, 0.0f, -centerDepth, 1.0f));
			const float backOff = roundedRadius + settings.CasterDistance;
			const Mat4 lightView = glm::lookAt(center - direction * backOff, center, up);
			Mat4 lightProjection =
				glm::ortho(-roundedRadius, roundedRadius, -roundedRadius, roundedRadius, 0.0f, backOff + roundedRadius);

			// Snap the projected world origin to a texel so the rasterized shadow does not crawl.
			const Mat4 viewProjection = lightProjection * lightView;
			Vector4 origin = viewProjection * Vector4(0.0f, 0.0f, 0.0f, 1.0f);
			origin *= resolution * 0.5f;
			const Vector2 rounded(std::round(origin.x), std::round(origin.y));
			const Vector2 offset = (rounded - Vector2(origin)) * (2.0f / resolution);
			lightProjection[3][0] += offset.x;
			lightProjection[3][1] += offset.y;

			cascades[static_cast<std::size_t>(index)].ViewProjection = lightProjection * lightView;
			cascades[static_cast<std::size_t>(index)].SplitFar = sliceFar;
			cascades[static_cast<std::size_t>(index)].TexelWorldSize = 2.0f * roundedRadius / resolution;
			sliceNear = sliceFar;
		}

		return cascades;
	}

} // namespace Tension
