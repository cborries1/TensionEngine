#include "Tension/Renderer/Sampling.h"

#include <algorithm>
#include <cmath>

namespace Tension
{

	namespace
	{

		float RadicalInverse(std::uint32_t bits)
		{
			bits = (bits << 16u) | (bits >> 16u);
			bits = ((bits & 0x55555555u) << 1u) | ((bits & 0xAAAAAAAAu) >> 1u);
			bits = ((bits & 0x33333333u) << 2u) | ((bits & 0xCCCCCCCCu) >> 2u);
			bits = ((bits & 0x0F0F0F0Fu) << 4u) | ((bits & 0xF0F0F0F0u) >> 4u);
			bits = ((bits & 0x00FF00FFu) << 8u) | ((bits & 0xFF00FF00u) >> 8u);
			return static_cast<float>(bits) * 2.3283064365386963e-10f;
		}

	} // namespace

	Sample2D Hammersley(int index, int count)
	{
		Sample2D sample;
		sample.U = count > 0 ? static_cast<float>(index) / static_cast<float>(count) : 0.0f;
		sample.V = RadicalInverse(static_cast<std::uint32_t>(index));
		return sample;
	}

	Vector3 CosineSampleHemisphere(float u, float v)
	{
		const float radius = std::sqrt(std::clamp(u, 0.0f, 1.0f));
		const float phi = TwoPi * v;
		const float z = std::sqrt(std::max(0.0f, 1.0f - u));
		return Vector3(radius * std::cos(phi), radius * std::sin(phi), z);
	}

	Vector3 UniformSampleHemisphere(float u, float v)
	{
		const float z = std::clamp(u, 0.0f, 1.0f);
		const float radius = std::sqrt(std::max(0.0f, 1.0f - z * z));
		const float phi = TwoPi * v;
		return Vector3(radius * std::cos(phi), radius * std::sin(phi), z);
	}

	void OrthonormalBasis(Vector3 normal, Vector3& tangent, Vector3& bitangent)
	{
		const Vector3 axis = std::abs(normal.z) < 0.999f ? Vector3(0.0f, 0.0f, 1.0f) : Vector3(1.0f, 0.0f, 0.0f);
		tangent = SafeNormalize(glm::cross(axis, normal), Vector3(1.0f, 0.0f, 0.0f));
		bitangent = glm::cross(normal, tangent);
	}

} // namespace Tension
