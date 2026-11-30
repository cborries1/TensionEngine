#pragma once

#include "Tension/Math/Math.h"

#include <cstdint>

namespace Tension
{

	struct Sample2D
	{
		float U = 0.0f;
		float V = 0.0f;
	};

	Sample2D Hammersley(int index, int count);
	Vector3 CosineSampleHemisphere(float u, float v);
	Vector3 UniformSampleHemisphere(float u, float v);
	void OrthonormalBasis(Vector3 normal, Vector3& tangent, Vector3& bitangent);

	inline Vector3 TangentToWorld(Vector3 sample, Vector3 tangent, Vector3 bitangent, Vector3 normal)
	{
		return tangent * sample.x + bitangent * sample.y + normal * sample.z;
	}

} // namespace Tension
