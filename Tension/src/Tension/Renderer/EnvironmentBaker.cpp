#include "Tension/Renderer/EnvironmentBaker.h"

#include "Tension/Renderer/ShaderLibrary.h"

#include <glm/gtc/packing.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

namespace Tension
{

	namespace
	{

		struct SkyConstants
		{
			float SunDirection[4];
			float SunColor[4];
			float ZenithColor[4];
			float HorizonColor[4];
			float GroundColor[4];
		};

		struct Vec4Constants
		{
			float Params[4];
		};

		std::uint32_t MipCount(std::uint32_t size)
		{
			std::uint32_t count = 1;
			while ((size >> count) > 0)
				++count;
			return count;
		}

		nvrhi::BindingLayoutHandle ComputeLayout(nvrhi::IDevice* device, bool sourceTexture, bool sampler,
												 std::uint32_t constantBytes)
		{
			nvrhi::BindingLayoutDesc desc;
			desc.setVisibility(nvrhi::ShaderType::Compute);
			if (sourceTexture)
				desc.addItem(nvrhi::BindingLayoutItem::Texture_SRV(0));
			if (sampler)
				desc.addItem(nvrhi::BindingLayoutItem::Sampler(0));
			desc.addItem(nvrhi::BindingLayoutItem::Texture_UAV(0));
			desc.addItem(nvrhi::BindingLayoutItem::PushConstants(0, constantBytes));
			return device->createBindingLayout(desc);
		}

		nvrhi::ComputePipelineHandle ComputePipeline(nvrhi::IDevice* device, nvrhi::IShader* shader,
													 nvrhi::IBindingLayout* layout)
		{
			nvrhi::ComputePipelineDesc desc;
			desc.setComputeShader(shader).addBindingLayout(layout);
			return device->createComputePipeline(desc);
		}

		nvrhi::TextureSubresourceSet CubeMip(std::uint32_t mip)
		{
			return nvrhi::TextureSubresourceSet(mip, 1, 0, 6);
		}

	} // namespace

	bool EnvironmentBaker::Initialize(nvrhi::IDevice* device, std::string& error)
	{
		m_Device = device;

		nvrhi::SamplerDesc clamp;
		clamp.setAllFilters(true).setAllAddressModes(nvrhi::SamplerAddressMode::Clamp);
		m_LinearClamp = device->createSampler(clamp);
		nvrhi::SamplerDesc wrap;
		wrap.setAllFilters(true)
			.setAddressU(nvrhi::SamplerAddressMode::Wrap)
			.setAddressV(nvrhi::SamplerAddressMode::Clamp)
			.setAddressW(nvrhi::SamplerAddressMode::Clamp);
		m_LinearWrap = device->createSampler(wrap);

		m_SkyLayout = ComputeLayout(device, false, false, sizeof(SkyConstants));
		m_EquirectLayout = ComputeLayout(device, true, true, sizeof(Vec4Constants));
		m_DownsampleLayout = ComputeLayout(device, true, false, sizeof(Vec4Constants));
		m_ConvolveLayout = ComputeLayout(device, true, true, sizeof(Vec4Constants));
		m_BrdfLayout = ComputeLayout(device, false, false, sizeof(Vec4Constants));

		m_SkyPipeline = ComputePipeline(device, TN_CREATE_SHADER(device, Compute, sky_comp), m_SkyLayout);
		m_EquirectPipeline =
			ComputePipeline(device, TN_CREATE_SHADER(device, Compute, equirect_comp), m_EquirectLayout);
		m_DownsamplePipeline =
			ComputePipeline(device, TN_CREATE_SHADER(device, Compute, downsample_comp), m_DownsampleLayout);
		m_IrradiancePipeline =
			ComputePipeline(device, TN_CREATE_SHADER(device, Compute, irradiance_comp), m_ConvolveLayout);
		m_PrefilterPipeline =
			ComputePipeline(device, TN_CREATE_SHADER(device, Compute, prefilter_comp), m_ConvolveLayout);
		m_BrdfPipeline = ComputePipeline(device, TN_CREATE_SHADER(device, Compute, brdf_comp), m_BrdfLayout);
		if (!m_SkyPipeline || !m_EquirectPipeline || !m_DownsamplePipeline || !m_IrradiancePipeline ||
			!m_PrefilterPipeline || !m_BrdfPipeline)
		{
			error = "Environment bake pipelines failed to build";
			return false;
		}

		m_Irradiance = CreateCube(IrradianceFaceSize, 1, "Irradiance");
		m_Prefiltered = CreateCube(PrefilteredFaceSize, PrefilteredMipCount, "Prefiltered");

		nvrhi::TextureDesc lut;
		lut.setWidth(BrdfLutSize)
			.setHeight(BrdfLutSize)
			.setFormat(nvrhi::Format::RGBA16_FLOAT)
			.setIsUAV(true)
			.setDebugName("BrdfLut")
			.setInitialState(nvrhi::ResourceStates::ShaderResource)
			.setKeepInitialState(true);
		m_BrdfLut = device->createTexture(lut);
		return m_Irradiance && m_Prefiltered && m_BrdfLut;
	}

	nvrhi::TextureHandle EnvironmentBaker::CreateCube(std::uint32_t size, std::uint32_t mips, const char* name) const
	{
		nvrhi::TextureDesc desc;
		desc.setWidth(size)
			.setHeight(size)
			.setArraySize(6)
			.setMipLevels(mips)
			.setDimension(nvrhi::TextureDimension::TextureCube)
			.setFormat(nvrhi::Format::RGBA16_FLOAT)
			.setIsUAV(true)
			.setDebugName(name)
			.setInitialState(nvrhi::ResourceStates::ShaderResource)
			.setKeepInitialState(true);
		return m_Device->createTexture(desc);
	}

	void EnvironmentBaker::Dispatch(nvrhi::ICommandList* commands, nvrhi::IComputePipeline* pipeline,
									nvrhi::IBindingSet* binding, const void* constants, std::size_t constantBytes,
									std::uint32_t size, std::uint32_t layers) const
	{
		nvrhi::ComputeState state;
		state.setPipeline(pipeline).addBindingSet(binding);
		commands->setComputeState(state);
		commands->setPushConstants(constants, constantBytes);
		const std::uint32_t groups = (size + 7) / 8;
		commands->dispatch(groups, groups, layers);
	}

	void EnvironmentBaker::GenerateEnvironmentMips(nvrhi::ICommandList* commands)
	{
		for (std::uint32_t mip = 1; mip < m_EnvironmentMips; ++mip)
		{
			const std::uint32_t size = std::max(m_EnvironmentSize >> mip, 1u);
			nvrhi::BindingSetDesc desc;
			desc.addItem(nvrhi::BindingSetItem::Texture_SRV(0, m_Environment, nvrhi::Format::UNKNOWN, CubeMip(mip - 1),
															nvrhi::TextureDimension::Texture2DArray))
				.addItem(nvrhi::BindingSetItem::Texture_UAV(0, m_Environment, nvrhi::Format::UNKNOWN, CubeMip(mip),
															nvrhi::TextureDimension::Texture2DArray))
				.addItem(nvrhi::BindingSetItem::PushConstants(0, sizeof(Vec4Constants)));
			nvrhi::BindingSetHandle binding = m_Device->createBindingSet(desc, m_DownsampleLayout);
			const Vec4Constants constants{{static_cast<float>(size), 0.0f, 0.0f, 0.0f}};
			Dispatch(commands, m_DownsamplePipeline, binding, &constants, sizeof(constants), size, 6);
		}
	}

	void EnvironmentBaker::BakeFromEnvironment(nvrhi::ICommandList* commands)
	{
		GenerateEnvironmentMips(commands);

		const auto convolveBinding = [&](nvrhi::ITexture* target, std::uint32_t mip)
		{
			nvrhi::BindingSetDesc desc;
			desc.addItem(nvrhi::BindingSetItem::Texture_SRV(0, m_Environment, nvrhi::Format::UNKNOWN,
															nvrhi::AllSubresources,
															nvrhi::TextureDimension::TextureCube))
				.addItem(nvrhi::BindingSetItem::Sampler(0, m_LinearClamp))
				.addItem(nvrhi::BindingSetItem::Texture_UAV(0, target, nvrhi::Format::UNKNOWN, CubeMip(mip),
															nvrhi::TextureDimension::Texture2DArray))
				.addItem(nvrhi::BindingSetItem::PushConstants(0, sizeof(Vec4Constants)));
			return m_Device->createBindingSet(desc, m_ConvolveLayout);
		};

		const float environmentSize = static_cast<float>(m_EnvironmentSize);
		const float environmentMips = static_cast<float>(m_EnvironmentMips);
		{
			const Vec4Constants constants{
				{static_cast<float>(IrradianceFaceSize), environmentSize, environmentMips, 0.0f}};
			Dispatch(commands, m_IrradiancePipeline, convolveBinding(m_Irradiance, 0), &constants, sizeof(constants),
					 IrradianceFaceSize, 6);
		}

		for (std::uint32_t mip = 0; mip < PrefilteredMipCount; ++mip)
		{
			const std::uint32_t size = std::max(PrefilteredFaceSize >> mip, 1u);
			const float roughness = static_cast<float>(mip) / static_cast<float>(PrefilteredMipCount - 1);
			const Vec4Constants constants{{static_cast<float>(size), roughness, environmentSize, environmentMips}};
			Dispatch(commands, m_PrefilterPipeline, convolveBinding(m_Prefiltered, mip), &constants, sizeof(constants),
					 size, 6);
		}
	}

	bool EnvironmentBaker::Update(nvrhi::ICommandList* commands, const RenderEnvironment& environment,
								  const RenderSun& sun, bool hasSun)
	{
		bool recorded = false;
		if (!m_BrdfBaked)
		{
			nvrhi::BindingSetDesc desc;
			desc.addItem(nvrhi::BindingSetItem::Texture_UAV(0, m_BrdfLut))
				.addItem(nvrhi::BindingSetItem::PushConstants(0, sizeof(Vec4Constants)));
			nvrhi::BindingSetHandle binding = m_Device->createBindingSet(desc, m_BrdfLayout);
			const Vec4Constants constants{{static_cast<float>(BrdfLutSize), 0.0f, 0.0f, 0.0f}};
			Dispatch(commands, m_BrdfPipeline, binding, &constants, sizeof(constants), BrdfLutSize, 1);
			m_BrdfBaked = true;
			recorded = true;
		}

		BakeKey key;
		key.Valid = true;
		if (environment.Hdri != nullptr && !environment.Hdri->Pixels.IsEmpty())
		{
			key.Hdri = environment.Hdri;
			key.Revision = environment.Hdri->Revision;
		}
		else
		{
			// The procedural sky depends on the sun. Quantize so tiny drags do not rebake every frame.
			const Vector3 direction = hasSun ? glm::normalize(sun.Direction) : Vector3(0.0f, -1.0f, 0.0f);
			key.SunDirection = glm::round(direction * 512.0f) / 512.0f;
			key.SunColor = hasSun ? glm::round(sun.Color * 256.0f) / 256.0f : Vector3(1.0f);
			key.SunIntensity = hasSun ? std::round(sun.Intensity * 64.0f) / 64.0f : 0.0f;
		}
		if (key == m_Baked)
			return recorded;
		m_Baked = key;

		const bool procedural = key.Hdri == nullptr;
		const std::uint32_t faceSize = procedural ? SkyFaceSize : HdriFaceSize;
		if (!m_Environment || m_EnvironmentSize != faceSize)
		{
			m_EnvironmentSize = faceSize;
			m_EnvironmentMips = MipCount(faceSize);
			m_Environment = CreateCube(faceSize, m_EnvironmentMips, "Environment");
		}
		m_Procedural = procedural;

		if (procedural)
		{
			const Vector3 towardSun = -key.SunDirection;
			SkyConstants constants{};
			constants.SunDirection[0] = towardSun.x;
			constants.SunDirection[1] = towardSun.y;
			constants.SunDirection[2] = towardSun.z;
			constants.SunDirection[3] = static_cast<float>(faceSize);
			constants.SunColor[0] = key.SunColor.x;
			constants.SunColor[1] = key.SunColor.y;
			constants.SunColor[2] = key.SunColor.z;
			constants.SunColor[3] = key.SunIntensity;
			// Sky radiance relative to a sun of intensity 3: bright enough to fill shadows, dim enough
			// that they keep their shape.
			const float zenith[4] = {0.10f, 0.26f, 0.72f, 0.75f};
			const float horizon[4] = {0.52f, 0.66f, 0.84f, 0.0f};
			const float ground[4] = {0.20f, 0.19f, 0.18f, 0.0f};
			std::copy(std::begin(zenith), std::end(zenith), constants.ZenithColor);
			std::copy(std::begin(horizon), std::end(horizon), constants.HorizonColor);
			std::copy(std::begin(ground), std::end(ground), constants.GroundColor);

			nvrhi::BindingSetDesc desc;
			desc.addItem(nvrhi::BindingSetItem::Texture_UAV(0, m_Environment, nvrhi::Format::UNKNOWN, CubeMip(0),
															nvrhi::TextureDimension::Texture2DArray))
				.addItem(nvrhi::BindingSetItem::PushConstants(0, sizeof(SkyConstants)));
			nvrhi::BindingSetHandle binding = m_Device->createBindingSet(desc, m_SkyLayout);
			Dispatch(commands, m_SkyPipeline, binding, &constants, sizeof(constants), faceSize, 6);
		}
		else
		{
			const Image& image = key.Hdri->Pixels;
			nvrhi::TextureDesc desc;
			desc.setWidth(static_cast<std::uint32_t>(image.Width()))
				.setHeight(static_cast<std::uint32_t>(image.Height()))
				.setFormat(nvrhi::Format::RGBA16_FLOAT)
				.setDebugName("EnvironmentSource")
				.setInitialState(nvrhi::ResourceStates::ShaderResource)
				.setKeepInitialState(true);
			m_Equirect = m_Device->createTexture(desc);

			const std::size_t pixelCount = static_cast<std::size_t>(image.Width()) * image.Height();
			std::vector<std::uint16_t> halves(pixelCount * 4);
			const float* source = image.Rgb32();
			for (std::size_t pixel = 0; pixel < pixelCount; ++pixel)
			{
				halves[pixel * 4 + 0] = glm::packHalf1x16(source[pixel * 3 + 0]);
				halves[pixel * 4 + 1] = glm::packHalf1x16(source[pixel * 3 + 1]);
				halves[pixel * 4 + 2] = glm::packHalf1x16(source[pixel * 3 + 2]);
				halves[pixel * 4 + 3] = glm::packHalf1x16(1.0f);
			}
			commands->writeTexture(m_Equirect, 0, 0, halves.data(),
								   static_cast<std::size_t>(image.Width()) * 4 * sizeof(std::uint16_t));

			nvrhi::BindingSetDesc bindingDesc;
			bindingDesc.addItem(nvrhi::BindingSetItem::Texture_SRV(0, m_Equirect))
				.addItem(nvrhi::BindingSetItem::Sampler(0, m_LinearWrap))
				.addItem(nvrhi::BindingSetItem::Texture_UAV(0, m_Environment, nvrhi::Format::UNKNOWN, CubeMip(0),
															nvrhi::TextureDimension::Texture2DArray))
				.addItem(nvrhi::BindingSetItem::PushConstants(0, sizeof(Vec4Constants)));
			nvrhi::BindingSetHandle binding = m_Device->createBindingSet(bindingDesc, m_EquirectLayout);
			// Half floats top out at 65504. Clamping below that keeps the prefilter free of infinities.
			const Vec4Constants constants{{static_cast<float>(faceSize), 60000.0f, 0.0f, 0.0f}};
			Dispatch(commands, m_EquirectPipeline, binding, &constants, sizeof(constants), faceSize, 6);
		}

		BakeFromEnvironment(commands);
		return true;
	}

} // namespace Tension
