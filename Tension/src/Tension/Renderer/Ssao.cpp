#include "Tension/Renderer/Ssao.h"

#include "Tension/Renderer/Sampling.h"

#include <algorithm>
#include <cmath>

namespace Tension
{

	std::string SsaoSettings::Validate() const
	{
		if (SampleCount < 1 || SampleCount > MaxSamples)
			return "SSAO sample count must be from 1 to 32";
		if (Radius <= 0.0f || Bias < 0.0f || Power <= 0.0f)
			return "SSAO radius, bias, and power must be positive";
		if (NoiseSize < 1 || NoiseSize > 8)
			return "SSAO noise size must be from 1 to 8";

		return {};
	}

	SsaoKernel SsaoKernel::Create(const SsaoSettings& settings)
	{
		SsaoKernel kernel;
		kernel.m_Settings = settings;
		const int sampleCount = std::max(settings.SampleCount, 1);
		kernel.m_Samples.resize(static_cast<std::size_t>(sampleCount));
		for (int i = 0; i < sampleCount; ++i)
		{
			const Sample2D sample = Hammersley(i, sampleCount);
			const float scaleT = sampleCount == 1 ? 1.0f : static_cast<float>(i) / static_cast<float>(sampleCount - 1);
			const float scale = glm::mix(0.1f, 1.0f, scaleT * scaleT);
			kernel.m_Samples[static_cast<std::size_t>(i)] = UniformSampleHemisphere(sample.U, sample.V) * scale;
		}

		const int noiseCount = settings.NoiseSize * settings.NoiseSize;
		kernel.m_Noise.resize(static_cast<std::size_t>(std::max(noiseCount, 1)));
		for (int i = 0; i < noiseCount; ++i)
		{
			const Sample2D sample = Hammersley(i * 17 + 3, std::max(noiseCount, 1));
			const float angle = sample.V * TwoPi;
			kernel.m_Noise[static_cast<std::size_t>(i)] = Vector2(std::cos(angle), std::sin(angle));
		}

		return kernel;
	}

	Vector3 SsaoKernel::ViewPosition(float viewZ, float u, float v, const Camera& camera) const
	{
		const float tanHalf = std::tan(camera.FovY() * 0.5f);
		const float ndcX = u * 2.0f - 1.0f;
		const float ndcY = v * 2.0f - 1.0f;
		const float depth = -viewZ;
		return Vector3(ndcX * camera.Aspect() * tanHalf * depth, ndcY * tanHalf * depth, viewZ);
	}

	std::vector<float> SsaoKernel::Evaluate(const float* viewZ, const Vector3* normals, int width, int height,
											const Camera& camera) const
	{
		std::vector<float> occlusion(static_cast<std::size_t>(std::max(width, 0) * std::max(height, 0)), 0.0f);
		if (viewZ == nullptr || normals == nullptr || width <= 0 || height <= 0 || m_Samples.empty() || m_Noise.empty())
			return occlusion;

		for (int y = 0; y < height; ++y)
		{
			for (int x = 0; x < width; ++x)
			{
				const std::size_t pixel = static_cast<std::size_t>(y * width + x);
				const float originZ = viewZ[pixel];
				const float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(width);
				const float v = (static_cast<float>(y) + 0.5f) / static_cast<float>(height);
				const Vector3 origin = ViewPosition(originZ, u, v, camera);
				const Vector3 normal = SafeNormalize(normals[pixel], Vector3(0.0f, 0.0f, 1.0f));
				const Vector2 noise = m_Noise[static_cast<std::size_t>(
					(y % m_Settings.NoiseSize) * m_Settings.NoiseSize + (x % m_Settings.NoiseSize))];
				const Vector3 tangent = SafeNormalize(Vector3(noise.x, noise.y, 0.0f) -
														  normal * glm::dot(normal, Vector3(noise.x, noise.y, 0.0f)),
													  Vector3(1.0f, 0.0f, 0.0f));
				const Vector3 bitangent = glm::cross(normal, tangent);

				float blocked = 0.0f;
				for (const Vector3& sample : m_Samples)
				{
					const Vector3 offset = TangentToWorld(sample, tangent, bitangent, normal) * m_Settings.Radius;
					const Vector3 position = origin + offset;
					if (position.z >= -camera.NearPlane() || position.z <= -camera.FarPlane())
						continue;

					const float sampleU =
						(position.x / (-position.z * std::tan(camera.FovY() * 0.5f) * camera.Aspect()) + 1.0f) * 0.5f;
					const float sampleV = (position.y / (-position.z * std::tan(camera.FovY() * 0.5f)) + 1.0f) * 0.5f;
					if (sampleU < 0.0f || sampleV < 0.0f || sampleU >= 1.0f || sampleV >= 1.0f)
						continue;

					const int sampleX = std::min(static_cast<int>(sampleU * static_cast<float>(width)), width - 1);
					const int sampleY = std::min(static_cast<int>(sampleV * static_cast<float>(height)), height - 1);
					const float storedZ = viewZ[static_cast<std::size_t>(sampleY * width + sampleX)];
					const float range = 1.0f - std::clamp(std::abs(origin.z - storedZ) / m_Settings.Radius, 0.0f, 1.0f);
					if (storedZ >= position.z + m_Settings.Bias)
						blocked += range;
				}

				const float average = blocked / static_cast<float>(m_Samples.size());
				occlusion[pixel] = std::pow(std::clamp(average, 0.0f, 1.0f), m_Settings.Power);
			}
		}

		return occlusion;
	}

	std::vector<float> SsaoKernel::Blur(const float* occlusion, const float* viewZ, int width, int height) const
	{
		std::vector<float> blurred(static_cast<std::size_t>(std::max(width, 0) * std::max(height, 0)), 0.0f);
		if (occlusion == nullptr || viewZ == nullptr || width <= 0 || height <= 0)
			return blurred;

		constexpr int radius = 2;
		constexpr float spatialSigma = 1.5f;
		const float depthSigma = std::max(m_Settings.Radius * 0.25f, 1.0e-3f);
		for (int y = 0; y < height; ++y)
		{
			for (int x = 0; x < width; ++x)
			{
				const std::size_t pixel = static_cast<std::size_t>(y * width + x);
				float sum = 0.0f;
				float weightSum = 0.0f;
				for (int dy = -radius; dy <= radius; ++dy)
				{
					for (int dx = -radius; dx <= radius; ++dx)
					{
						const int sx = std::clamp(x + dx, 0, width - 1);
						const int sy = std::clamp(y + dy, 0, height - 1);
						const std::size_t sample = static_cast<std::size_t>(sy * width + sx);
						const float spatial = std::exp(-(dx * dx + dy * dy) / (2.0f * spatialSigma * spatialSigma));
						const float depthDelta = viewZ[pixel] - viewZ[sample];
						const float depthWeight =
							std::exp(-(depthDelta * depthDelta) / (2.0f * depthSigma * depthSigma));
						const float weight = spatial * depthWeight;
						sum += occlusion[sample] * weight;
						weightSum += weight;
					}
				}

				blurred[pixel] = weightSum > 0.0f ? sum / weightSum : occlusion[pixel];
			}
		}

		return blurred;
	}

} // namespace Tension
