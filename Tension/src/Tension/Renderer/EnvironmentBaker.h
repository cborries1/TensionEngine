#pragma once

#include "Tension/Renderer/RenderScene.h"

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <string>

namespace Tension
{

	// Bakes image-based lighting on the GPU: an environment cube from the procedural sky or an HDR
	// image, a cosine-convolved irradiance cube, a GGX-prefiltered specular cube with one roughness
	// per mip, and the split-sum BRDF lookup table. A bake runs only when its inputs change.
	class EnvironmentBaker
	{
	public:
		static constexpr std::uint32_t SkyFaceSize = 256;
		static constexpr std::uint32_t HdriFaceSize = 1024;
		static constexpr std::uint32_t IrradianceFaceSize = 32;
		static constexpr std::uint32_t PrefilteredFaceSize = 256;
		static constexpr std::uint32_t PrefilteredMipCount = 6;
		static constexpr std::uint32_t BrdfLutSize = 128;

		bool Initialize(nvrhi::IDevice* device, std::string& error);

		// Records any bake the inputs require. Returns true when it recorded work.
		bool Update(nvrhi::ICommandList* commands, const RenderEnvironment& environment, const RenderSun& sun,
					bool hasSun);

		nvrhi::ITexture* GetEnvironment() const
		{
			return m_Environment;
		}
		nvrhi::ITexture* GetIrradiance() const
		{
			return m_Irradiance;
		}
		nvrhi::ITexture* GetPrefiltered() const
		{
			return m_Prefiltered;
		}
		nvrhi::ITexture* GetBrdfLut() const
		{
			return m_BrdfLut;
		}
		bool IsProcedural() const
		{
			return m_Procedural;
		}

	private:
		struct BakeKey
		{
			const EnvironmentImage* Hdri = nullptr;
			std::uint64_t Revision = 0;
			Vector3 SunDirection{0.0f};
			Vector3 SunColor{0.0f};
			float SunIntensity = 0.0f;
			bool Valid = false;

			bool operator==(const BakeKey& other) const = default;
		};

		nvrhi::TextureHandle CreateCube(std::uint32_t size, std::uint32_t mips, const char* name) const;
		void Dispatch(nvrhi::ICommandList* commands, nvrhi::IComputePipeline* pipeline, nvrhi::IBindingSet* binding,
					  const void* constants, std::size_t constantBytes, std::uint32_t size, std::uint32_t layers) const;
		void BakeFromEnvironment(nvrhi::ICommandList* commands);
		void GenerateEnvironmentMips(nvrhi::ICommandList* commands);

		nvrhi::DeviceHandle m_Device;
		nvrhi::SamplerHandle m_LinearClamp;
		nvrhi::SamplerHandle m_LinearWrap;

		nvrhi::BindingLayoutHandle m_SkyLayout;
		nvrhi::BindingLayoutHandle m_EquirectLayout;
		nvrhi::BindingLayoutHandle m_DownsampleLayout;
		nvrhi::BindingLayoutHandle m_ConvolveLayout;
		nvrhi::BindingLayoutHandle m_BrdfLayout;
		nvrhi::ComputePipelineHandle m_SkyPipeline;
		nvrhi::ComputePipelineHandle m_EquirectPipeline;
		nvrhi::ComputePipelineHandle m_DownsamplePipeline;
		nvrhi::ComputePipelineHandle m_IrradiancePipeline;
		nvrhi::ComputePipelineHandle m_PrefilterPipeline;
		nvrhi::ComputePipelineHandle m_BrdfPipeline;

		nvrhi::TextureHandle m_Equirect;
		nvrhi::TextureHandle m_Environment;
		nvrhi::TextureHandle m_Irradiance;
		nvrhi::TextureHandle m_Prefiltered;
		nvrhi::TextureHandle m_BrdfLut;
		std::uint32_t m_EnvironmentSize = 0;
		std::uint32_t m_EnvironmentMips = 0;
		bool m_BrdfBaked = false;
		bool m_Procedural = true;
		BakeKey m_Baked;
	};

} // namespace Tension
