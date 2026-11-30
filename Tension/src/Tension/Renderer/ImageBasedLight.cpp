#include "Tension/Renderer/ImageBasedLight.h"

#include "Tension/Renderer/PbrBrdf.h"
#include "Tension/Renderer/Sampling.h"

#include <algorithm>
#include <cmath>

namespace Tension
{

	namespace
	{

		Vector3 FaceDirection(int face, int x, int y, int faceSize)
		{
			const float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(faceSize) * 2.0f - 1.0f;
			const float v = (static_cast<float>(y) + 0.5f) / static_cast<float>(faceSize) * 2.0f - 1.0f;
			switch (face)
			{
				case 0:
					return Vector3(1.0f, -v, -u);
				case 1:
					return Vector3(-1.0f, -v, u);
				case 2:
					return Vector3(u, 1.0f, v);
				case 3:
					return Vector3(u, -1.0f, -v);
				case 4:
					return Vector3(u, -v, 1.0f);
				default:
					return Vector3(-u, -v, -1.0f);
			}
		}

		Vector3 SampleEquirectangular(const Image& image, Vector3 direction)
		{
			direction = SafeNormalize(direction, Vector3(1.0f, 0.0f, 0.0f));
			const float phi = std::atan2(direction.z, direction.x);
			const float u = phi / TwoPi + 0.5f;
			const float v = std::acos(std::clamp(direction.y, -1.0f, 1.0f)) / Pi;
			const float wrappedU = u - std::floor(u);
			return image.SampleRgb32(wrappedU, std::clamp(v, 0.0f, 1.0f), true);
		}

		int MipFaceSize(int baseSize, int level)
		{
			int size = baseSize;
			for (int i = 0; i < level; ++i)
				size = std::max(1, size / 2);
			return size;
		}

		Vector2 IntegrateBrdf(float nDotV, float roughness, int sampleCount)
		{
			if (roughness <= 1.0e-4f)
				return Vector2(1.0f, 0.0f);

			const Vector3 view(std::sqrt(std::max(0.0f, 1.0f - nDotV * nDotV)), 0.0f, nDotV);
			float scale = 0.0f;
			float bias = 0.0f;
			for (int i = 0; i < sampleCount; ++i)
			{
				const Sample2D sample = Hammersley(i, sampleCount);
				const Vector3 halfVector = PbrBrdf::ImportanceSampleGgx(sample.U, sample.V, roughness);
				const Vector3 light = 2.0f * glm::dot(view, halfVector) * halfVector - view;
				const float nDotL = std::max(light.z, 0.0f);
				const float nDotH = std::max(halfVector.z, 0.0f);
				const float vDotH = std::max(glm::dot(view, halfVector), 0.0f);
				if (nDotL <= 0.0f || nDotH <= 0.0f || nDotV <= 0.0f)
					continue;

				const float geometry = PbrBrdf::GeometrySmithIbl(nDotV, nDotL, roughness);
				const float visibility = (geometry * vDotH) / (nDotH * nDotV);
				const float fresnel = std::pow(1.0f - vDotH, 5.0f);
				scale += (1.0f - fresnel) * visibility;
				bias += fresnel * visibility;
			}

			const float inverseCount = 1.0f / static_cast<float>(sampleCount);
			return Vector2(scale * inverseCount, bias * inverseCount);
		}

		Cubemap MakeEnvironment(const Image& equirectangular, int faceSize)
		{
			Cubemap cubemap = Cubemap::Allocate(faceSize);
			for (int face = 0; face < 6; ++face)
			{
				for (int y = 0; y < faceSize; ++y)
				{
					for (int x = 0; x < faceSize; ++x)
					{
						const Vector3 direction = FaceDirection(face, x, y, faceSize);
						cubemap.Store(face, x, y, SampleEquirectangular(equirectangular, direction));
					}
				}
			}

			return cubemap;
		}

		Cubemap MakeIrradiance(const Cubemap& environment, int faceSize, int sampleCount)
		{
			Cubemap cubemap = Cubemap::Allocate(faceSize);
			for (int face = 0; face < 6; ++face)
			{
				for (int y = 0; y < faceSize; ++y)
				{
					for (int x = 0; x < faceSize; ++x)
					{
						const Vector3 normal =
							SafeNormalize(FaceDirection(face, x, y, faceSize), Vector3(0.0f, 1.0f, 0.0f));
						Vector3 tangent;
						Vector3 bitangent;
						OrthonormalBasis(normal, tangent, bitangent);
						Vector3 sum(0.0f);
						for (int i = 0; i < sampleCount; ++i)
						{
							const Sample2D sample = Hammersley(i, sampleCount);
							const Vector3 hemisphere = CosineSampleHemisphere(sample.U, sample.V);
							const Vector3 direction = TangentToWorld(hemisphere, tangent, bitangent, normal);
							sum += environment.Sample(direction);
						}

						cubemap.Store(face, x, y, sum / static_cast<float>(sampleCount));
					}
				}
			}

			return cubemap;
		}

		Cubemap MakeSpecularMip(const Cubemap& environment, int faceSize, float roughness, int sampleCount)
		{
			Cubemap cubemap = Cubemap::Allocate(faceSize);
			for (int face = 0; face < 6; ++face)
			{
				for (int y = 0; y < faceSize; ++y)
				{
					for (int x = 0; x < faceSize; ++x)
					{
						const Vector3 normal =
							SafeNormalize(FaceDirection(face, x, y, faceSize), Vector3(0.0f, 1.0f, 0.0f));
						if (roughness <= 1.0e-4f)
						{
							cubemap.Store(face, x, y, environment.Sample(normal));
							continue;
						}

						Vector3 tangent;
						Vector3 bitangent;
						OrthonormalBasis(normal, tangent, bitangent);
						Vector3 sum(0.0f);
						float weight = 0.0f;
						for (int i = 0; i < sampleCount; ++i)
						{
							const Sample2D sample = Hammersley(i, sampleCount);
							const Vector3 halfTangent = PbrBrdf::ImportanceSampleGgx(sample.U, sample.V, roughness);
							const Vector3 halfVector = TangentToWorld(halfTangent, tangent, bitangent, normal);
							const Vector3 light = 2.0f * glm::dot(normal, halfVector) * halfVector - normal;
							const float nDotL = glm::dot(normal, light);
							if (nDotL <= 0.0f)
								continue;

							sum += environment.Sample(light) * nDotL;
							weight += nDotL;
						}

						cubemap.Store(face, x, y, weight > 0.0f ? sum / weight : environment.Sample(normal));
					}
				}
			}

			return cubemap;
		}

	} // namespace

	Cubemap Cubemap::Allocate(int faceSize)
	{
		Cubemap cubemap;
		cubemap.m_FaceSize = faceSize;
		cubemap.m_Texels.assign(static_cast<std::size_t>(6 * faceSize * faceSize), Vector3(0.0f));
		return cubemap;
	}

	int Cubemap::TexelIndex(int face, int x, int y) const
	{
		return (face * m_FaceSize + y) * m_FaceSize + x;
	}

	void Cubemap::Store(int face, int x, int y, Vector3 color)
	{
		m_Texels[static_cast<std::size_t>(TexelIndex(face, x, y))] = color;
	}

	Vector3 Cubemap::Load(int face, int x, int y) const
	{
		return m_Texels[static_cast<std::size_t>(TexelIndex(face, x, y))];
	}

	Vector3 Cubemap::Sample(Vector3 direction) const
	{
		direction = SafeNormalize(direction, Vector3(0.0f, 1.0f, 0.0f));
		const Vector3 absolute = glm::abs(direction);
		int face = 0;
		float major = direction.x;
		float u = -direction.z;
		float v = -direction.y;
		if (absolute.x >= absolute.y && absolute.x >= absolute.z)
		{
			if (direction.x >= 0.0f)
			{
				face = 0;
				major = direction.x;
				u = -direction.z;
				v = -direction.y;
			}
			else
			{
				face = 1;
				major = -direction.x;
				u = direction.z;
				v = -direction.y;
			}
		}
		else if (absolute.y >= absolute.x && absolute.y >= absolute.z)
		{
			if (direction.y >= 0.0f)
			{
				face = 2;
				major = direction.y;
				u = direction.x;
				v = direction.z;
			}
			else
			{
				face = 3;
				major = -direction.y;
				u = direction.x;
				v = -direction.z;
			}
		}
		else if (direction.z >= 0.0f)
		{
			face = 4;
			major = direction.z;
			u = direction.x;
			v = -direction.y;
		}
		else
		{
			face = 5;
			major = -direction.z;
			u = -direction.x;
			v = -direction.y;
		}

		if (std::abs(major) <= 1.0e-8f)
			return Vector3(0.0f);

		const float texelU = (u / major + 1.0f) * 0.5f * static_cast<float>(m_FaceSize) - 0.5f;
		const float texelV = (v / major + 1.0f) * 0.5f * static_cast<float>(m_FaceSize) - 0.5f;
		const int x0 = std::clamp(static_cast<int>(std::floor(texelU)), 0, m_FaceSize - 1);
		const int y0 = std::clamp(static_cast<int>(std::floor(texelV)), 0, m_FaceSize - 1);
		const int x1 = std::min(x0 + 1, m_FaceSize - 1);
		const int y1 = std::min(y0 + 1, m_FaceSize - 1);
		const float tx = std::clamp(texelU - std::floor(texelU), 0.0f, 1.0f);
		const float ty = std::clamp(texelV - std::floor(texelV), 0.0f, 1.0f);
		const Vector3 row0 = glm::mix(Load(face, x0, y0), Load(face, x1, y0), tx);
		const Vector3 row1 = glm::mix(Load(face, x0, y1), Load(face, x1, y1), tx);
		return glm::mix(row0, row1, ty);
	}

	std::string IblSettings::Validate() const
	{
		const auto inRange = [](int value, int maxValue) { return value >= 1 && value <= maxValue; };
		if (!inRange(EnvironmentFaceSize, 256) || !inRange(IrradianceFaceSize, 256) ||
			!inRange(SpecularFaceSize, 256) || !inRange(BrdfLutSize, 256))
			return "IBL face size must be from 1 to 256";
		if (SpecularMipCount < 1 || SpecularMipCount > 8)
			return "IBL specular mip count must be from 1 to 8";
		if (!inRange(IrradianceSampleCount, 2048) || !inRange(SpecularSampleCount, 2048) ||
			!inRange(BrdfSampleCount, 2048))
			return "IBL sample count must be from 1 to 2048";

		return {};
	}

	ImageBasedLight ImageBasedLight::Bake(const Image& equirectangular, const IblSettings& settings, std::string& error)
	{
		error = settings.Validate();
		if (!error.empty())
			return {};
		if (!equirectangular.IsFloat() || equirectangular.IsEmpty())
		{
			error = "IBL bake requires a linear HDR image";
			return {};
		}

		ImageBasedLight light;
		light.m_Environment = MakeEnvironment(equirectangular, settings.EnvironmentFaceSize);
		light.m_Irradiance =
			MakeIrradiance(light.m_Environment, settings.IrradianceFaceSize, settings.IrradianceSampleCount);
		light.m_Specular.reserve(static_cast<std::size_t>(settings.SpecularMipCount));
		for (int level = 0; level < settings.SpecularMipCount; ++level)
		{
			const float roughness = settings.SpecularMipCount == 1
										? 0.0f
										: static_cast<float>(level) / static_cast<float>(settings.SpecularMipCount - 1);
			const int faceSize = MipFaceSize(settings.SpecularFaceSize, level);
			light.m_Specular.push_back(
				MakeSpecularMip(light.m_Environment, faceSize, roughness, settings.SpecularSampleCount));
		}

		light.m_BrdfLutSize = settings.BrdfLutSize;
		light.m_BrdfLut.resize(static_cast<std::size_t>(settings.BrdfLutSize * settings.BrdfLutSize));
		for (int y = 0; y < settings.BrdfLutSize; ++y)
		{
			for (int x = 0; x < settings.BrdfLutSize; ++x)
			{
				const float nDotV = (static_cast<float>(x) + 0.5f) / static_cast<float>(settings.BrdfLutSize);
				const float roughness = (static_cast<float>(y) + 0.5f) / static_cast<float>(settings.BrdfLutSize);
				light.m_BrdfLut[static_cast<std::size_t>(y * settings.BrdfLutSize + x)] =
					IntegrateBrdf(nDotV, roughness, settings.BrdfSampleCount);
			}
		}

		return light;
	}

	ImageBasedLight ImageBasedLight::Neutral()
	{
		Image image = Image::AllocateRgb32(2, 1);
		image.StoreRgb32(0, 0, Vector3(0.5f));
		image.StoreRgb32(1, 0, Vector3(0.5f));

		IblSettings settings;
		settings.EnvironmentFaceSize = 2;
		settings.IrradianceFaceSize = 2;
		settings.SpecularFaceSize = 2;
		settings.SpecularMipCount = 2;
		settings.IrradianceSampleCount = 4;
		settings.SpecularSampleCount = 4;
		settings.BrdfLutSize = 4;
		settings.BrdfSampleCount = 8;

		std::string error;
		ImageBasedLight light = Bake(image, settings, error);
		return light;
	}

	Vector3 ImageBasedLight::SampleEnvironment(Vector3 direction) const
	{
		return m_Environment.Sample(direction);
	}

	Vector3 ImageBasedLight::SampleIrradiance(Vector3 normal) const
	{
		return m_Irradiance.Sample(normal);
	}

	Vector3 ImageBasedLight::SampleSpecular(Vector3 direction, float roughness) const
	{
		if (m_Specular.empty())
			return Vector3(0.0f);

		const float clamped = SaturateFactor(roughness);
		const float scaled = clamped * static_cast<float>(m_Specular.size() - 1);
		const int level0 = std::clamp(static_cast<int>(std::floor(scaled)), 0, static_cast<int>(m_Specular.size()) - 1);
		const int level1 = std::min(level0 + 1, static_cast<int>(m_Specular.size()) - 1);
		const float t = scaled - static_cast<float>(level0);
		return glm::mix(m_Specular[static_cast<std::size_t>(level0)].Sample(direction),
						m_Specular[static_cast<std::size_t>(level1)].Sample(direction), t);
	}

	Vector2 ImageBasedLight::SampleBrdf(float nDotV, float roughness) const
	{
		if (roughness <= 1.0e-4f)
			return Vector2(1.0f, 0.0f);
		if (m_BrdfLutSize <= 0 || m_BrdfLut.empty())
			return Vector2(0.0f);

		const float x = SaturateFactor(nDotV) * static_cast<float>(m_BrdfLutSize) - 0.5f;
		const float y = SaturateFactor(roughness) * static_cast<float>(m_BrdfLutSize) - 0.5f;
		const int x0 = std::clamp(static_cast<int>(std::floor(x)), 0, m_BrdfLutSize - 1);
		const int y0 = std::clamp(static_cast<int>(std::floor(y)), 0, m_BrdfLutSize - 1);
		const int x1 = std::min(x0 + 1, m_BrdfLutSize - 1);
		const int y1 = std::min(y0 + 1, m_BrdfLutSize - 1);
		const float tx = std::clamp(x - std::floor(x), 0.0f, 1.0f);
		const float ty = std::clamp(y - std::floor(y), 0.0f, 1.0f);
		const Vector2 row0 = glm::mix(m_BrdfLut[static_cast<std::size_t>(y0 * m_BrdfLutSize + x0)],
									  m_BrdfLut[static_cast<std::size_t>(y0 * m_BrdfLutSize + x1)], tx);
		const Vector2 row1 = glm::mix(m_BrdfLut[static_cast<std::size_t>(y1 * m_BrdfLutSize + x0)],
									  m_BrdfLut[static_cast<std::size_t>(y1 * m_BrdfLutSize + x1)], tx);
		return glm::mix(row0, row1, ty);
	}

} // namespace Tension
