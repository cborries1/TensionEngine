#pragma once

#include "Tension/Renderer/PbrMaterial.h"
#include "Tension/Renderer/Texture.h"

#include <vector>

namespace Tension
{

	struct DirectionalLight
	{
		// Direction the light travels, from the source toward the scene.
		Vector3 Direction{0.0f, -1.0f, 0.0f};
		Vector3 Color{1.0f, 1.0f, 1.0f};
		float Intensity = 1.0f;
	};

	struct PbrShade
	{
		// Punctual light, shadow, and emission. Unlit materials write base color here.
		Vector3 Direct{0.0f};
		// Image-based light after material occlusion. Unlit materials leave this at zero.
		Vector3 Indirect{0.0f};
		float Alpha = 1.0f;
	};

	class ImageBasedLight;

	// Cook-Torrance metallic-roughness evaluation shared by the CPU reference and the GPU shaders.
	// GGX alpha is at least 1e-4 so a roughness of zero stays defined.
	// Direct diffuse divides by pi. Image-based diffuse does not: the irradiance cubemap already
	// stores the cosine-weighted average of incoming radiance.
	class PbrBrdf
	{
	public:
		static float DistributionGgx(float nDotH, float roughness);
		static float GeometrySmithDirect(float nDotV, float nDotL, float roughness);
		static float GeometrySmithIbl(float nDotV, float nDotL, float roughness);
		static Vector3 FresnelSchlick(float cosTheta, Vector3 f0);
		static Vector3 FresnelSchlickRoughness(float cosTheta, Vector3 f0, float roughness);
		static Vector3 ImportanceSampleGgx(float u, float v, float roughness);

		static Vector4 SampleTexture(const Texture* texture, Vector2 uv, bool srgb);
		static float DecodeSrgb(float encoded);
		static bool PassesAlphaMask(const PbrMaterial& material, float alpha);

		static PbrShade Shade(const PbrMaterial& material, const std::vector<Texture>* textures, Vector2 uv,
							  Vector3 normal, Vector3 viewDirection, const DirectionalLight& light, float shadow,
							  const ImageBasedLight* environment);
	};

} // namespace Tension
