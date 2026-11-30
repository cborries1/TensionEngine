#include "Tension/Renderer/HdrPipeline.h"

#include <algorithm>
#include <cmath>

namespace Tension
{

	namespace
	{

		float AcesChannel(float value)
		{
			const float a = 2.51f;
			const float b = 0.03f;
			const float c = 2.43f;
			const float d = 0.59f;
			const float e = 0.14f;
			const float mapped = (value * (a * value + b)) / (value * (c * value + d) + e);
			return std::clamp(mapped, 0.0f, 1.0f);
		}

		float EncodeSrgbChannel(float linear)
		{
			const float clamped = std::clamp(linear, 0.0f, 1.0f);
			if (clamped <= 0.0031308f)
				return 12.92f * clamped;

			return 1.055f * std::pow(clamped, 1.0f / 2.4f) - 0.055f;
		}

	} // namespace

	Vector3 HdrPipeline::Tonemap(Vector3 linearHdr, const HdrPipeline& pipeline)
	{
		const Vector3 exposed = linearHdr * std::max(pipeline.Exposure, 0.0f);
		return Vector3(AcesChannel(exposed.x), AcesChannel(exposed.y), AcesChannel(exposed.z));
	}

	Vector3 HdrPipeline::EncodeSrgb(Vector3 linear)
	{
		return Vector3(EncodeSrgbChannel(linear.x), EncodeSrgbChannel(linear.y), EncodeSrgbChannel(linear.z));
	}

	Vector3 HdrPipeline::Present(Vector3 linearHdr, const HdrPipeline& pipeline)
	{
		return EncodeSrgb(Tonemap(linearHdr, pipeline));
	}

} // namespace Tension
