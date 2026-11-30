#pragma once

#include "Tension/Math/Math.h"

namespace Tension
{

	enum class TonemapOperator
	{
		Aces
	};

	// HDR frame targets and the tonemap that presents them.
	// Scene color is linear RGBA16 float. The presented image is sRGB RGBA8.
	struct HdrPipeline
	{
		TonemapOperator Operator = TonemapOperator::Aces;
		float Exposure = 1.0f;

		static constexpr int SceneColorBytesPerChannel = 2;
		static constexpr int PresentBytesPerChannel = 1;

		static Vector3 Tonemap(Vector3 linearHdr, const HdrPipeline& pipeline);
		static Vector3 EncodeSrgb(Vector3 linear);
		static Vector3 Present(Vector3 linearHdr, const HdrPipeline& pipeline);
	};

} // namespace Tension
