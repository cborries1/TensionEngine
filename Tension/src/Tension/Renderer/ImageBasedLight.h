#pragma once

#include "Tension/Renderer/Image.h"

#include <string>
#include <vector>

namespace Tension
{

	// Face order is +X, -X, +Y, -Y, +Z, -Z.
	class Cubemap
	{
	public:
		static Cubemap Allocate(int faceSize);

		int FaceSize() const
		{
			return m_FaceSize;
		}
		bool IsEmpty() const
		{
			return m_FaceSize <= 0;
		}

		void Store(int face, int x, int y, Vector3 color);
		Vector3 Load(int face, int x, int y) const;
		Vector3 Sample(Vector3 direction) const;

	private:
		int TexelIndex(int face, int x, int y) const;

		int m_FaceSize = 0;
		std::vector<Vector3> m_Texels;
	};

	struct IblSettings
	{
		int EnvironmentFaceSize = 64;
		int IrradianceFaceSize = 16;
		int SpecularFaceSize = 32;
		int SpecularMipCount = 5;
		int IrradianceSampleCount = 64;
		int SpecularSampleCount = 32;
		int BrdfLutSize = 32;
		int BrdfSampleCount = 64;

		std::string Validate() const;
	};

	// Image-based light baked from an equirectangular linear HDR image.
	// Irradiance texels are the cosine-weighted average of incoming radiance.
	// Specular mips are GGX prefiltered environment maps. Roughness 0 copies the mirror direction.
	// The BRDF LUT stores the split-sum scale (x) and bias (y).
	class ImageBasedLight
	{
	public:
		static ImageBasedLight Bake(const Image& equirectangular, const IblSettings& settings, std::string& error);
		static ImageBasedLight Neutral();

		bool IsValid() const
		{
			return !m_Environment.IsEmpty() && !m_Irradiance.IsEmpty() && !m_Specular.empty() && !m_BrdfLut.empty();
		}

		const Cubemap& Environment() const
		{
			return m_Environment;
		}
		const Cubemap& Irradiance() const
		{
			return m_Irradiance;
		}
		const std::vector<Cubemap>& Specular() const
		{
			return m_Specular;
		}
		const std::vector<Vector2>& BrdfLut() const
		{
			return m_BrdfLut;
		}
		int BrdfLutSize() const
		{
			return m_BrdfLutSize;
		}

		Vector3 SampleEnvironment(Vector3 direction) const;
		Vector3 SampleIrradiance(Vector3 normal) const;
		Vector3 SampleSpecular(Vector3 direction, float roughness) const;
		Vector2 SampleBrdf(float nDotV, float roughness) const;

	private:
		Cubemap m_Environment;
		Cubemap m_Irradiance;
		std::vector<Cubemap> m_Specular;
		std::vector<Vector2> m_BrdfLut;
		int m_BrdfLutSize = 0;
	};

} // namespace Tension
