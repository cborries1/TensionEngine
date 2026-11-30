#pragma once

#include "Tension/Math/Math.h"

#include <cstdint>
#include <string>

namespace Tension
{

	enum class AlphaMode
	{
		Opaque,
		Mask,
		Blend
	};

	// glTF metallic-roughness material.
	// A texture index of -1 means the slot is unbound. Unbound color textures sample as white,
	// so the factors are the shaded values. MetallicFactor and RoughnessFactor are in [0, 1].
	struct PbrMaterial
	{
		std::string Name;
		Vector4 BaseColorFactor{1.0f, 1.0f, 1.0f, 1.0f};
		float MetallicFactor = 1.0f;
		float RoughnessFactor = 1.0f;
		Vector3 EmissiveFactor{0.0f, 0.0f, 0.0f};
		AlphaMode Alpha = AlphaMode::Opaque;
		float AlphaCutoff = 0.5f;
		bool DoubleSided = false;
		bool Unlit = false;
		float NormalScale = 1.0f;
		float OcclusionStrength = 1.0f;
		int BaseColorTexture = -1;
		int MetallicRoughnessTexture = -1;
		int NormalTexture = -1;
		int OcclusionTexture = -1;
		int EmissiveTexture = -1;
	};

	inline float SaturateFactor(float value)
	{
		if (value < 0.0f)
			return 0.0f;
		if (value > 1.0f)
			return 1.0f;
		return value;
	}

} // namespace Tension
