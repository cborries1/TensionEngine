#pragma once

#include "Tension/Renderer/Camera.h"

#include <cstdint>
#include <string>
#include <vector>

namespace Tension
{

	struct SsaoSettings
	{
		static constexpr int MaxSamples = 32;

		int SampleCount = 24;
		float Radius = 0.5f;
		float Bias = 0.025f;
		float Power = 2.0f;
		int NoiseSize = 4;

		std::string Validate() const;
	};

	// Hemisphere SSAO kernel. Occlusion is 0 on an unoccluded surface and 1 when every sample is blocked.
	// Evaluate reads a view-space Z image (negative in front of the camera) and view-space normals.
	class SsaoKernel
	{
	public:
		static SsaoKernel Create(const SsaoSettings& settings);

		const SsaoSettings& Settings() const
		{
			return m_Settings;
		}
		const std::vector<Vector3>& Samples() const
		{
			return m_Samples;
		}
		const std::vector<Vector2>& Noise() const
		{
			return m_Noise;
		}

		std::vector<float> Evaluate(const float* viewZ, const Vector3* normals, int width, int height,
									const Camera& camera) const;
		std::vector<float> Blur(const float* occlusion, const float* viewZ, int width, int height) const;

	private:
		Vector3 ViewPosition(float viewZ, float u, float v, const Camera& camera) const;

		SsaoSettings m_Settings{};
		std::vector<Vector3> m_Samples;
		std::vector<Vector2> m_Noise;
	};

} // namespace Tension
