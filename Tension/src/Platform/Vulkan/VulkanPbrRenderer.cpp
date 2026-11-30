#include "Platform/Vulkan/VulkanGraphicsDevice.h"

#include <cstring>
#include <vector>

namespace Tension
{

	namespace
	{

		struct DrawPush
		{
			float Model[16];
			float BaseColor[4];
			float EmissiveMetallic[4];
			float RoughnessOcclusion[4];
			float Alpha[4];
		};

		struct FrameUniform
		{
			float ViewProjection[16];
			float ShadowViewProjection[16];
			float InverseProjection[16];
			float CameraPosition[4];
			float LightDirection[4];
			float LightColor[4];
			float ShadowParams[4];
			float PcfTaps[16][4];
			float SsaoSamples[32][4];
			float SsaoParams[4];
			float FrameParams[4];
		};

		static_assert(sizeof(DrawPush) == 128, "Draw push constants are 8 vec4s");
		static_assert(sizeof(FrameUniform) == 1056, "Frame uniform matches the std140 shader block");

		void StoreMatrix(float* destination, const Mat4& matrix)
		{
			std::memcpy(destination, &matrix[0][0], sizeof(float) * 16);
		}

		Mat4 FlipProjectionY(Mat4 projection)
		{
			projection[1][1] *= -1.0f;
			return projection;
		}

		nvrhi::SamplerHandle SamplerFor(const VulkanPbrResources& resources, const Texture* texture)
		{
			if (texture == nullptr)
				return resources.LinearWrap;

			const bool nearest = texture->Sampler.Magnification == TextureFilter::Nearest ||
								 texture->Sampler.Minification == TextureFilter::Nearest;
			const bool clamp = texture->Sampler.WrapU == TextureWrap::ClampToEdge ||
							   texture->Sampler.WrapV == TextureWrap::ClampToEdge;
			if (nearest)
				return resources.NearestClamp;
			if (clamp)
				return resources.LinearClamp;
			return resources.LinearWrap;
		}

		nvrhi::ShaderHandle CreateShader(nvrhi::IDevice* device, nvrhi::ShaderType type, const SpirvBinary& binary)
		{
			nvrhi::ShaderDesc desc;
			desc.setShaderType(type).setEntryName("main");
			return device->createShader(desc, binary.Words.data(), binary.Words.size() * sizeof(std::uint32_t));
		}

		nvrhi::BufferHandle CreateFrameBuffer(nvrhi::IDevice* device)
		{
			nvrhi::BufferDesc desc;
			desc.setByteSize(sizeof(FrameUniform))
				.setIsConstantBuffer(true)
				.setDebugName("PbrFrame")
				.enableAutomaticStateTracking(nvrhi::ResourceStates::ConstantBuffer);
			return device->createBuffer(desc);
		}

		nvrhi::TextureHandle CreateTarget(nvrhi::IDevice* device, std::uint32_t width, std::uint32_t height,
										  nvrhi::Format format, bool depth, const char* name)
		{
			nvrhi::TextureDesc desc;
			desc.setWidth(width)
				.setHeight(height)
				.setFormat(format)
				.setIsRenderTarget(true)
				.setDebugName(name)
				.setInitialState(depth ? nvrhi::ResourceStates::DepthWrite : nvrhi::ResourceStates::RenderTarget)
				.setKeepInitialState(true);
			desc.isShaderResource = true;
			if (depth)
				desc.setClearValue(nvrhi::Color(1.0f));
			return device->createTexture(desc);
		}

		nvrhi::TextureHandle SolidTexture(nvrhi::IDevice* device, nvrhi::ICommandList* commands, std::uint8_t red,
										  std::uint8_t green, std::uint8_t blue, std::uint8_t alpha, const char* name)
		{
			nvrhi::TextureDesc desc;
			desc.setWidth(1)
				.setHeight(1)
				.setFormat(nvrhi::Format::RGBA8_UNORM)
				.setDebugName(name)
				.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
			nvrhi::TextureHandle texture = device->createTexture(desc);
			const std::uint8_t pixels[4] = {red, green, blue, alpha};
			commands->writeTexture(texture, 0, 0, pixels, 4);
			return texture;
		}

		nvrhi::TextureHandle UploadTexture(nvrhi::IDevice* device, nvrhi::ICommandList* commands, const Texture& source)
		{
			if (source.IsEmpty() || source.Base().IsFloat())
				return nullptr;

			const Image& image = source.Base();
			nvrhi::TextureDesc desc;
			desc.setWidth(static_cast<std::uint32_t>(image.Width()))
				.setHeight(static_cast<std::uint32_t>(image.Height()))
				.setMipLevels(static_cast<std::uint32_t>(source.Mips.size()))
				.setFormat(nvrhi::Format::RGBA8_UNORM)
				.setDebugName(source.Name.empty() ? "MaterialTexture" : source.Name)
				.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
			nvrhi::TextureHandle texture = device->createTexture(desc);
			for (std::uint32_t mip = 0; mip < source.Mips.size(); ++mip)
			{
				const Image& level = source.Mips[mip];
				commands->writeTexture(texture, 0, mip, level.Rgba8(), static_cast<std::size_t>(level.Width()) * 4u);
			}
			return texture;
		}

		nvrhi::TextureHandle UploadCubemap(nvrhi::IDevice* device, nvrhi::ICommandList* commands,
										   const Cubemap& cubemap, const std::vector<Cubemap>* mips, const char* name)
		{
			const int faceSize = cubemap.FaceSize();
			const std::uint32_t mipCount = mips != nullptr ? static_cast<std::uint32_t>(mips->size()) : 1u;
			nvrhi::TextureDesc desc;
			desc.setWidth(static_cast<std::uint32_t>(faceSize))
				.setHeight(static_cast<std::uint32_t>(faceSize))
				.setArraySize(1)
				.setMipLevels(mipCount)
				.setDimension(nvrhi::TextureDimension::TextureCube)
				.setFormat(nvrhi::Format::RGBA32_FLOAT)
				.setDebugName(name)
				.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
			nvrhi::TextureHandle texture = device->createTexture(desc);

			const auto writeFace = [&](const Cubemap& source, std::uint32_t mip, std::uint32_t face)
			{
				const int size = source.FaceSize();
				std::vector<float> pixels(static_cast<std::size_t>(size * size * 4));
				for (int y = 0; y < size; ++y)
				{
					for (int x = 0; x < size; ++x)
					{
						const Vector3 color = source.Load(static_cast<int>(face), x, y);
						const std::size_t offset = static_cast<std::size_t>((y * size + x) * 4);
						pixels[offset] = color.x;
						pixels[offset + 1] = color.y;
						pixels[offset + 2] = color.z;
						pixels[offset + 3] = 1.0f;
					}
				}
				commands->writeTexture(texture, face, mip, pixels.data(),
									   static_cast<std::size_t>(size) * sizeof(float) * 4u);
			};

			if (mips == nullptr)
			{
				for (std::uint32_t face = 0; face < 6; ++face)
					writeFace(cubemap, 0, face);
			}
			else
			{
				for (std::uint32_t mip = 0; mip < mipCount; ++mip)
				{
					for (std::uint32_t face = 0; face < 6; ++face)
						writeFace((*mips)[mip], mip, face);
				}
			}

			return texture;
		}

		nvrhi::TextureHandle UploadBrdf(nvrhi::IDevice* device, nvrhi::ICommandList* commands,
										const ImageBasedLight& light)
		{
			const int size = light.BrdfLutSize();
			nvrhi::TextureDesc desc;
			desc.setWidth(static_cast<std::uint32_t>(size))
				.setHeight(static_cast<std::uint32_t>(size))
				.setFormat(nvrhi::Format::RGBA32_FLOAT)
				.setDebugName("BrdfLut")
				.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
			nvrhi::TextureHandle texture = device->createTexture(desc);
			std::vector<float> pixels(static_cast<std::size_t>(size * size * 4));
			for (int y = 0; y < size; ++y)
			{
				for (int x = 0; x < size; ++x)
				{
					const Vector2 value = light.BrdfLut()[static_cast<std::size_t>(y * size + x)];
					const std::size_t offset = static_cast<std::size_t>((y * size + x) * 4);
					pixels[offset] = value.x;
					pixels[offset + 1] = value.y;
					pixels[offset + 2] = 0.0f;
					pixels[offset + 3] = 1.0f;
				}
			}
			commands->writeTexture(texture, 0, 0, pixels.data(), static_cast<std::size_t>(size) * sizeof(float) * 4u);
			return texture;
		}

		FrameUniform MakeUniform(const RenderWorld& world, const PreparedFrame& frame)
		{
			FrameUniform uniform{};
			const Mat4 projection = FlipProjectionY(frame.Projection);
			const Mat4 shadowProjection = FlipProjectionY(frame.ShadowProjection);
			StoreMatrix(uniform.ViewProjection, projection * frame.View);
			StoreMatrix(uniform.ShadowViewProjection, shadowProjection * frame.ShadowView);
			StoreMatrix(uniform.InverseProjection, glm::inverse(projection));
			uniform.CameraPosition[0] = world.SceneCamera.Position().x;
			uniform.CameraPosition[1] = world.SceneCamera.Position().y;
			uniform.CameraPosition[2] = world.SceneCamera.Position().z;
			uniform.CameraPosition[3] = frame.Hdr.Exposure;
			uniform.LightDirection[0] = world.Sun.Direction.x;
			uniform.LightDirection[1] = world.Sun.Direction.y;
			uniform.LightDirection[2] = world.Sun.Direction.z;
			uniform.LightDirection[3] = world.Sun.Intensity;
			uniform.LightColor[0] = world.Sun.Color.x;
			uniform.LightColor[1] = world.Sun.Color.y;
			uniform.LightColor[2] = world.Sun.Color.z;
			uniform.LightColor[3] = frame.Shadows.DepthBias;
			uniform.ShadowParams[0] = frame.Shadows.NormalBias;
			uniform.ShadowParams[1] = static_cast<float>(frame.Shadows.Resolution);
			uniform.ShadowParams[2] = frame.Shadows.LightSize;
			uniform.ShadowParams[3] = frame.Shadows.MaxSoftnessTexels;
			const std::size_t taps = std::min(frame.ShadowPcfOffsets.size(), std::size_t{16});
			for (std::size_t i = 0; i < taps; ++i)
			{
				uniform.PcfTaps[i][0] = frame.ShadowPcfOffsets[i].x;
				uniform.PcfTaps[i][1] = frame.ShadowPcfOffsets[i].y;
				uniform.PcfTaps[i][2] = i < frame.ShadowPcfWeights.size() ? frame.ShadowPcfWeights[i] : 0.0f;
			}
			const std::size_t samples = std::min(frame.SsaoSamples.size(), std::size_t{32});
			for (std::size_t i = 0; i < samples; ++i)
			{
				uniform.SsaoSamples[i][0] = frame.SsaoSamples[i].x;
				uniform.SsaoSamples[i][1] = frame.SsaoSamples[i].y;
				uniform.SsaoSamples[i][2] = frame.SsaoSamples[i].z;
			}
			uniform.SsaoParams[0] = frame.AmbientOcclusion.Radius;
			uniform.SsaoParams[1] = frame.AmbientOcclusion.Bias;
			uniform.SsaoParams[2] = frame.AmbientOcclusion.Power;
			uniform.SsaoParams[3] = static_cast<float>(frame.SsaoSamples.size());
			uniform.FrameParams[0] = static_cast<float>(taps);
			uniform.FrameParams[1] =
				frame.Environment != nullptr ? static_cast<float>(frame.Environment->Specular().size()) : 1.0f;
			uniform.FrameParams[2] = static_cast<float>(frame.Width);
			uniform.FrameParams[3] = static_cast<float>(frame.Height);
			return uniform;
		}

		DrawPush MakePush(const Mat4& model, const PbrMaterial& material)
		{
			DrawPush push{};
			StoreMatrix(push.Model, model);
			push.BaseColor[0] = material.BaseColorFactor.x;
			push.BaseColor[1] = material.BaseColorFactor.y;
			push.BaseColor[2] = material.BaseColorFactor.z;
			push.BaseColor[3] = material.BaseColorFactor.w;
			push.EmissiveMetallic[0] = material.EmissiveFactor.x;
			push.EmissiveMetallic[1] = material.EmissiveFactor.y;
			push.EmissiveMetallic[2] = material.EmissiveFactor.z;
			push.EmissiveMetallic[3] = material.MetallicFactor;
			push.RoughnessOcclusion[0] = material.RoughnessFactor;
			push.RoughnessOcclusion[1] = material.NormalScale;
			push.RoughnessOcclusion[2] = material.OcclusionStrength;
			push.RoughnessOcclusion[3] = material.Unlit ? 1.0f : 0.0f;
			push.Alpha[0] = material.Alpha == AlphaMode::Blend ? 2.0f : material.Alpha == AlphaMode::Mask ? 1.0f : 0.0f;
			push.Alpha[1] = material.AlphaCutoff;
			push.Alpha[2] = material.DoubleSided ? 1.0f : 0.0f;
			return push;
		}

		bool BuildPipelines(nvrhi::IDevice* device, const PbrShaderBinaries& binaries, VulkanPbrResources& resources,
							std::string& error)
		{
			resources.DepthVertex = CreateShader(device, nvrhi::ShaderType::Vertex, binaries.DepthVertex);
			resources.DepthFragment = CreateShader(device, nvrhi::ShaderType::Pixel, binaries.DepthFragment);
			resources.GeometryVertex = CreateShader(device, nvrhi::ShaderType::Vertex, binaries.GeometryVertex);
			resources.GeometryFragment = CreateShader(device, nvrhi::ShaderType::Pixel, binaries.GeometryFragment);
			resources.FullscreenVertex = CreateShader(device, nvrhi::ShaderType::Vertex, binaries.FullscreenVertex);
			resources.SsaoFragment = CreateShader(device, nvrhi::ShaderType::Pixel, binaries.SsaoFragment);
			resources.BlurFragment = CreateShader(device, nvrhi::ShaderType::Pixel, binaries.BlurFragment);
			resources.TonemapFragment = CreateShader(device, nvrhi::ShaderType::Pixel, binaries.TonemapFragment);
			if (!resources.DepthVertex || !resources.GeometryVertex || !resources.GeometryFragment ||
				!resources.FullscreenVertex || !resources.SsaoFragment || !resources.BlurFragment ||
				!resources.TonemapFragment)
			{
				error = "PBR shader module creation failed";
				return false;
			}

			const nvrhi::VertexAttributeDesc attributes[] = {
				nvrhi::VertexAttributeDesc()
					.setName("POSITION")
					.setFormat(nvrhi::Format::RGB32_FLOAT)
					.setOffset(0)
					.setElementStride(sizeof(MeshVertex)),
				nvrhi::VertexAttributeDesc()
					.setName("NORMAL")
					.setFormat(nvrhi::Format::RGB32_FLOAT)
					.setOffset(12)
					.setElementStride(sizeof(MeshVertex)),
				nvrhi::VertexAttributeDesc()
					.setName("TANGENT")
					.setFormat(nvrhi::Format::RGBA32_FLOAT)
					.setOffset(24)
					.setElementStride(sizeof(MeshVertex)),
				nvrhi::VertexAttributeDesc()
					.setName("TEXCOORD")
					.setFormat(nvrhi::Format::RG32_FLOAT)
					.setOffset(40)
					.setElementStride(sizeof(MeshVertex)),
			};
			resources.Input = device->createInputLayout(attributes, 4);

			nvrhi::BindingLayoutDesc depthLayout;
			depthLayout.setVisibility(nvrhi::ShaderType::Vertex)
				.addItem(nvrhi::BindingLayoutItem::ConstantBuffer(0))
				.addItem(nvrhi::BindingLayoutItem::PushConstants(0, sizeof(DrawPush)));
			resources.DepthLayout = device->createBindingLayout(depthLayout);

			nvrhi::BindingLayoutDesc frameLayout;
			frameLayout.setVisibility(nvrhi::ShaderType::AllGraphics)
				.addItem(nvrhi::BindingLayoutItem::ConstantBuffer(0))
				.addItem(nvrhi::BindingLayoutItem::PushConstants(0, sizeof(DrawPush)));
			resources.FrameLayout = device->createBindingLayout(frameLayout);

			nvrhi::BindingLayoutDesc ssaoFrameLayout;
			ssaoFrameLayout.setVisibility(nvrhi::ShaderType::Pixel)
				.addItem(nvrhi::BindingLayoutItem::ConstantBuffer(0));
			resources.SsaoFrameLayout = device->createBindingLayout(ssaoFrameLayout);

			nvrhi::BindingLayoutDesc materialLayout;
			materialLayout.setVisibility(nvrhi::ShaderType::Pixel);
			for (std::uint32_t slot = 0; slot < 9; ++slot)
				materialLayout.addItem(nvrhi::BindingLayoutItem::Texture_SRV(slot));
			for (std::uint32_t slot = 0; slot < 3; ++slot)
				materialLayout.addItem(nvrhi::BindingLayoutItem::Sampler(slot));
			resources.MaterialLayout = device->createBindingLayout(materialLayout);

			nvrhi::BindingLayoutDesc ssaoLayout;
			ssaoLayout.setVisibility(nvrhi::ShaderType::Pixel)
				.addItem(nvrhi::BindingLayoutItem::Texture_SRV(0))
				.addItem(nvrhi::BindingLayoutItem::Texture_SRV(1))
				.addItem(nvrhi::BindingLayoutItem::Sampler(0));
			resources.SsaoLayout = device->createBindingLayout(ssaoLayout);

			nvrhi::BindingLayoutDesc blurLayout;
			blurLayout.setVisibility(nvrhi::ShaderType::Pixel)
				.addItem(nvrhi::BindingLayoutItem::Texture_SRV(0))
				.addItem(nvrhi::BindingLayoutItem::Texture_SRV(1))
				.addItem(nvrhi::BindingLayoutItem::Sampler(0))
				.addItem(nvrhi::BindingLayoutItem::PushConstants(0, sizeof(float) * 4));
			resources.BlurLayout = device->createBindingLayout(blurLayout);

			nvrhi::BindingLayoutDesc tonemapLayout;
			tonemapLayout.setVisibility(nvrhi::ShaderType::Pixel)
				.addItem(nvrhi::BindingLayoutItem::Texture_SRV(0))
				.addItem(nvrhi::BindingLayoutItem::Texture_SRV(1))
				.addItem(nvrhi::BindingLayoutItem::Texture_SRV(2))
				.addItem(nvrhi::BindingLayoutItem::Sampler(0))
				.addItem(nvrhi::BindingLayoutItem::PushConstants(0, sizeof(float) * 4));
			resources.TonemapLayout = device->createBindingLayout(tonemapLayout);

			const auto pipeline = [&](nvrhi::ShaderHandle vertex, nvrhi::ShaderHandle pixel,
									  nvrhi::IBindingLayout* first, nvrhi::IBindingLayout* second,
									  nvrhi::RasterCullMode cull, bool blend, bool depth,
									  const nvrhi::FramebufferInfo& framebuffer)
			{
				nvrhi::GraphicsPipelineDesc desc;
				desc.setPrimType(nvrhi::PrimitiveType::TriangleList)
					.setVertexShader(vertex)
					.setPixelShader(pixel)
					.addBindingLayout(first);
				if (second != nullptr)
					desc.addBindingLayout(second);
				if (vertex == resources.DepthVertex || vertex == resources.GeometryVertex)
					desc.setInputLayout(resources.Input);
				desc.renderState.rasterState.setCullMode(cull).setFrontCounterClockwise(true).enableDepthClip();
				if (depth)
					desc.renderState.depthStencilState.enableDepthTest().enableDepthWrite().setDepthFunc(
						nvrhi::ComparisonFunc::Less);
				else
					desc.renderState.depthStencilState.disableDepthTest().disableDepthWrite();
				if (blend)
				{
					nvrhi::BlendState::RenderTarget target;
					target.enableBlend()
						.setSrcBlend(nvrhi::BlendFactor::SrcAlpha)
						.setDestBlend(nvrhi::BlendFactor::OneMinusSrcAlpha)
						.setSrcBlendAlpha(nvrhi::BlendFactor::One)
						.setDestBlendAlpha(nvrhi::BlendFactor::OneMinusSrcAlpha);
					desc.renderState.blendState.setRenderTarget(0, target).setRenderTarget(1, target);
				}
				return device->createGraphicsPipeline(desc, framebuffer);
			};

			nvrhi::FramebufferInfo shadowInfo;
			shadowInfo.setDepthFormat(nvrhi::Format::D32);
			nvrhi::FramebufferInfo geometryInfo;
			geometryInfo.addColorFormat(nvrhi::Format::RGBA16_FLOAT)
				.addColorFormat(nvrhi::Format::RGBA16_FLOAT)
				.addColorFormat(nvrhi::Format::RGBA16_FLOAT)
				.setDepthFormat(nvrhi::Format::D32);
			nvrhi::FramebufferInfo ssaoInfo;
			ssaoInfo.addColorFormat(nvrhi::Format::R16_FLOAT);
			nvrhi::FramebufferInfo presentInfo;
			presentInfo.addColorFormat(nvrhi::Format::RGBA8_UNORM);

			resources.DepthPipeline = pipeline(resources.DepthVertex, resources.DepthFragment, resources.DepthLayout,
											   nullptr, nvrhi::RasterCullMode::Back, false, true, shadowInfo);
			resources.DepthDoubleSided = pipeline(resources.DepthVertex, resources.DepthFragment, resources.DepthLayout,
												  nullptr, nvrhi::RasterCullMode::None, false, true, shadowInfo);
			resources.GeometryPipeline =
				pipeline(resources.GeometryVertex, resources.GeometryFragment, resources.FrameLayout,
						 resources.MaterialLayout, nvrhi::RasterCullMode::Back, false, true, geometryInfo);
			resources.GeometryDoubleSided =
				pipeline(resources.GeometryVertex, resources.GeometryFragment, resources.FrameLayout,
						 resources.MaterialLayout, nvrhi::RasterCullMode::None, false, true, geometryInfo);
			resources.BlendPipeline =
				pipeline(resources.GeometryVertex, resources.GeometryFragment, resources.FrameLayout,
						 resources.MaterialLayout, nvrhi::RasterCullMode::Back, true, true, geometryInfo);
			resources.BlendDoubleSided =
				pipeline(resources.GeometryVertex, resources.GeometryFragment, resources.FrameLayout,
						 resources.MaterialLayout, nvrhi::RasterCullMode::None, true, true, geometryInfo);
			resources.SsaoPipeline =
				pipeline(resources.FullscreenVertex, resources.SsaoFragment, resources.SsaoFrameLayout,
						 resources.SsaoLayout, nvrhi::RasterCullMode::None, false, false, ssaoInfo);
			resources.BlurPipeline = pipeline(resources.FullscreenVertex, resources.BlurFragment, resources.BlurLayout,
											  nullptr, nvrhi::RasterCullMode::None, false, false, ssaoInfo);
			resources.TonemapPipeline =
				pipeline(resources.FullscreenVertex, resources.TonemapFragment, resources.TonemapLayout, nullptr,
						 nvrhi::RasterCullMode::None, false, false, presentInfo);

			if (!resources.DepthPipeline || !resources.GeometryPipeline || !resources.SsaoPipeline ||
				!resources.BlurPipeline || !resources.TonemapPipeline)
			{
				error = "PBR pipeline creation failed";
				return false;
			}

			return true;
		}

	} // namespace

	VulkanGraphicsDevice::~VulkanGraphicsDevice()
	{
		m_Pbr.reset();
		if (m_Device)
			m_Device->waitForIdle();
		m_Device = nullptr;
		if (m_VulkanDevice != VK_NULL_HANDLE)
			vkDestroyDevice(m_VulkanDevice, nullptr);
		if (m_Instance != VK_NULL_HANDLE)
			vkDestroyInstance(m_Instance, nullptr);
	}

	GpuSubmitStatus VulkanGraphicsDevice::ExecutePbrFrame(const RenderWorld& world, const PreparedFrame& frame,
														  std::string& error)
	{
		if (!IsAcquired())
			return GpuSubmitStatus::NotAcquired;
		m_Messages.Clear();
		if (frame.Environment == nullptr || !frame.Environment->IsValid())
		{
			error = "Image-based light is missing";
			return GpuSubmitStatus::Failed;
		}

		std::string shaderError;
		if (!CompilePbrShaders(shaderError))
		{
			error = shaderError;
			return GpuSubmitStatus::Failed;
		}

		nvrhi::IDevice* device = m_Device;
		if (m_Pbr == nullptr)
			m_Pbr = std::make_unique<VulkanPbrResources>();
		VulkanPbrResources& resources = *m_Pbr;
		if (!resources.GeometryPipeline)
		{
			if (!BuildPipelines(device, m_Shaders, resources, error))
				return GpuSubmitStatus::Failed;
		}

		nvrhi::CommandListHandle commands = device->createCommandList();
		commands->open();
		if (!resources.Frame)
			resources.Frame = CreateFrameBuffer(device);
		if (!resources.White)
			resources.White = SolidTexture(device, commands, 255, 255, 255, 255, "White");
		if (!resources.FlatNormal)
			resources.FlatNormal = SolidTexture(device, commands, 128, 128, 255, 255, "FlatNormal");
		if (!resources.LinearWrap)
		{
			nvrhi::SamplerDesc wrap;
			wrap.minFilter = true;
			wrap.magFilter = true;
			wrap.mipFilter = true;
			wrap.addressU = nvrhi::SamplerAddressMode::Wrap;
			wrap.addressV = nvrhi::SamplerAddressMode::Wrap;
			wrap.addressW = nvrhi::SamplerAddressMode::Wrap;
			resources.LinearWrap = device->createSampler(wrap);

			nvrhi::SamplerDesc clamp = wrap;
			clamp.addressU = nvrhi::SamplerAddressMode::Clamp;
			clamp.addressV = nvrhi::SamplerAddressMode::Clamp;
			clamp.addressW = nvrhi::SamplerAddressMode::Clamp;
			resources.LinearClamp = device->createSampler(clamp);

			nvrhi::SamplerDesc nearest = clamp;
			nearest.minFilter = false;
			nearest.magFilter = false;
			nearest.mipFilter = false;
			resources.NearestClamp = device->createSampler(nearest);
		}

		if (resources.Width != frame.Width || resources.Height != frame.Height)
		{
			resources.Direct =
				CreateTarget(device, frame.Width, frame.Height, nvrhi::Format::RGBA16_FLOAT, false, "Direct");
			resources.Indirect =
				CreateTarget(device, frame.Width, frame.Height, nvrhi::Format::RGBA16_FLOAT, false, "Indirect");
			resources.Normal =
				CreateTarget(device, frame.Width, frame.Height, nvrhi::Format::RGBA16_FLOAT, false, "Normal");
			resources.Depth = CreateTarget(device, frame.Width, frame.Height, nvrhi::Format::D32, true, "Depth");
			resources.Ssao = CreateTarget(device, frame.Width, frame.Height, nvrhi::Format::R16_FLOAT, false, "Ssao");
			resources.SsaoBlur =
				CreateTarget(device, frame.Width, frame.Height, nvrhi::Format::R16_FLOAT, false, "SsaoBlur");
			resources.Present =
				CreateTarget(device, frame.Width, frame.Height, nvrhi::Format::RGBA8_UNORM, false, "Present");
			nvrhi::TextureDesc readback;
			readback.setWidth(frame.Width)
				.setHeight(frame.Height)
				.setFormat(nvrhi::Format::RGBA8_UNORM)
				.setDebugName("PresentReadback");
			resources.PresentReadback = device->createStagingTexture(readback, nvrhi::CpuAccessMode::Read);
			nvrhi::FramebufferDesc geometry;
			geometry.addColorAttachment(resources.Direct)
				.addColorAttachment(resources.Indirect)
				.addColorAttachment(resources.Normal);
			geometry.setDepthAttachment(resources.Depth);
			resources.GeometryFramebuffer = device->createFramebuffer(geometry);
			resources.SsaoFramebuffer =
				device->createFramebuffer(nvrhi::FramebufferDesc().addColorAttachment(resources.Ssao));
			resources.BlurFramebuffer =
				device->createFramebuffer(nvrhi::FramebufferDesc().addColorAttachment(resources.SsaoBlur));
			resources.PresentFramebuffer =
				device->createFramebuffer(nvrhi::FramebufferDesc().addColorAttachment(resources.Present));
			resources.Width = frame.Width;
			resources.Height = frame.Height;
		}

		if (resources.ShadowResolution != frame.Shadows.Resolution)
		{
			resources.Shadow = CreateTarget(device, frame.Shadows.Resolution, frame.Shadows.Resolution,
											nvrhi::Format::D32, true, "Shadow");
			resources.ShadowFramebuffer =
				device->createFramebuffer(nvrhi::FramebufferDesc().setDepthAttachment(resources.Shadow));
			resources.ShadowResolution = frame.Shadows.Resolution;
		}

		const FrameUniform uniform = MakeUniform(world, frame);
		commands->writeBuffer(resources.Frame, &uniform, sizeof(uniform));

		nvrhi::TextureHandle irradiance =
			UploadCubemap(device, commands, frame.Environment->Irradiance(), nullptr, "Irradiance");
		nvrhi::TextureHandle specular = UploadCubemap(device, commands, frame.Environment->Specular().front(),
													  &frame.Environment->Specular(), "Specular");
		nvrhi::TextureHandle brdf = UploadBrdf(device, commands, *frame.Environment);
		if (!irradiance || !specular || !brdf || !resources.Direct || !resources.Shadow)
		{
			commands->close();
			error = "PBR render target creation failed";
			return GpuSubmitStatus::Failed;
		}

		commands->clearDepthStencilTexture(resources.Shadow, nvrhi::AllSubresources, true, 1.0f, false, 0);
		commands->clearDepthStencilTexture(resources.Depth, nvrhi::AllSubresources, true, 1.0f, false, 0);
		commands->clearTextureFloat(resources.Direct, nvrhi::AllSubresources, nvrhi::Color(0.0f));
		commands->clearTextureFloat(resources.Indirect, nvrhi::AllSubresources, nvrhi::Color(0.0f));
		commands->clearTextureFloat(resources.Normal, nvrhi::AllSubresources, nvrhi::Color(0.0f, 0.0f, 1.0f, 1.0f));
		commands->clearTextureFloat(resources.Ssao, nvrhi::AllSubresources, nvrhi::Color(0.0f));

		nvrhi::BindingSetDesc frameSet;
		frameSet.addItem(nvrhi::BindingSetItem::ConstantBuffer(0, resources.Frame));
		nvrhi::BindingSetHandle geometryBinding = device->createBindingSet(frameSet, resources.FrameLayout);
		nvrhi::BindingSetHandle depthBinding = device->createBindingSet(frameSet, resources.DepthLayout);
		nvrhi::BindingSetHandle ssaoFrameBinding = device->createBindingSet(frameSet, resources.SsaoFrameLayout);

		const auto textureOr = [&](const Mesh& mesh, int index, nvrhi::TextureHandle fallback)
		{
			if (index < 0 || static_cast<std::size_t>(index) >= mesh.Textures.size())
				return fallback;
			nvrhi::TextureHandle uploaded =
				UploadTexture(device, commands, mesh.Textures[static_cast<std::size_t>(index)]);
			return uploaded ? uploaded : fallback;
		};

		const auto drawPrimitive = [&](const Mesh& mesh, const MeshPrimitive& primitive, const Mat4& model, bool shadow)
		{
			if (primitive.Vertices.empty() || primitive.Indices.empty())
				return;

			const PbrMaterial material = primitive.MaterialIndex < mesh.Materials.size()
											 ? mesh.Materials[primitive.MaterialIndex]
											 : PbrMaterial{};
			nvrhi::BufferDesc vertices;
			vertices.setByteSize(primitive.Vertices.size() * sizeof(MeshVertex))
				.setIsVertexBuffer(true)
				.setDebugName("MeshVertices")
				.enableAutomaticStateTracking(nvrhi::ResourceStates::VertexBuffer);
			nvrhi::BufferDesc indices;
			indices.setByteSize(primitive.Indices.size() * sizeof(std::uint32_t))
				.setIsIndexBuffer(true)
				.setDebugName("MeshIndices")
				.enableAutomaticStateTracking(nvrhi::ResourceStates::IndexBuffer);
			nvrhi::BufferHandle vertexBuffer = device->createBuffer(vertices);
			nvrhi::BufferHandle indexBuffer = device->createBuffer(indices);
			commands->writeBuffer(vertexBuffer, primitive.Vertices.data(), vertices.byteSize);
			commands->writeBuffer(indexBuffer, primitive.Indices.data(), indices.byteSize);

			nvrhi::GraphicsPipelineHandle pipeline = resources.GeometryPipeline;
			if (shadow)
				pipeline = material.DoubleSided ? resources.DepthDoubleSided : resources.DepthPipeline;
			else if (material.Alpha == AlphaMode::Blend)
				pipeline = material.DoubleSided ? resources.BlendDoubleSided : resources.BlendPipeline;
			else if (material.DoubleSided)
				pipeline = resources.GeometryDoubleSided;

			nvrhi::GraphicsState state;
			state.setPipeline(pipeline)
				.setFramebuffer(shadow ? resources.ShadowFramebuffer : resources.GeometryFramebuffer)
				.addBindingSet(shadow ? depthBinding : geometryBinding)
				.addVertexBuffer(nvrhi::VertexBufferBinding().setBuffer(vertexBuffer).setSlot(0))
				.setIndexBuffer(nvrhi::IndexBufferBinding().setBuffer(indexBuffer).setFormat(nvrhi::Format::R32_UINT));
			const nvrhi::Viewport viewport =
				shadow ? nvrhi::Viewport(static_cast<float>(frame.Shadows.Resolution),
										 static_cast<float>(frame.Shadows.Resolution))
					   : nvrhi::Viewport(static_cast<float>(frame.Width), static_cast<float>(frame.Height));
			state.viewport.addViewportAndScissorRect(viewport);

			if (!shadow)
			{
				const Texture* baseTexture =
					material.BaseColorTexture >= 0 &&
							static_cast<std::size_t>(material.BaseColorTexture) < mesh.Textures.size()
						? &mesh.Textures[static_cast<std::size_t>(material.BaseColorTexture)]
						: nullptr;
				nvrhi::BindingSetDesc materials;
				materials
					.addItem(nvrhi::BindingSetItem::Texture_SRV(
						0, textureOr(mesh, material.BaseColorTexture, resources.White)))
					.addItem(nvrhi::BindingSetItem::Texture_SRV(
						1, textureOr(mesh, material.MetallicRoughnessTexture, resources.White)))
					.addItem(nvrhi::BindingSetItem::Texture_SRV(
						2, textureOr(mesh, material.NormalTexture, resources.FlatNormal)))
					.addItem(nvrhi::BindingSetItem::Texture_SRV(
						3, textureOr(mesh, material.OcclusionTexture, resources.White)))
					.addItem(nvrhi::BindingSetItem::Texture_SRV(
						4, textureOr(mesh, material.EmissiveTexture, resources.White)))
					.addItem(nvrhi::BindingSetItem::Texture_SRV(5, irradiance, nvrhi::Format::UNKNOWN,
																nvrhi::AllSubresources,
																nvrhi::TextureDimension::TextureCube))
					.addItem(nvrhi::BindingSetItem::Texture_SRV(6, specular, nvrhi::Format::UNKNOWN,
																nvrhi::AllSubresources,
																nvrhi::TextureDimension::TextureCube))
					.addItem(nvrhi::BindingSetItem::Texture_SRV(7, brdf))
					.addItem(nvrhi::BindingSetItem::Texture_SRV(8, resources.Shadow))
					.addItem(nvrhi::BindingSetItem::Sampler(0, SamplerFor(resources, baseTexture)))
					.addItem(nvrhi::BindingSetItem::Sampler(1, resources.LinearClamp))
					.addItem(nvrhi::BindingSetItem::Sampler(2, resources.NearestClamp));
				state.addBindingSet(device->createBindingSet(materials, resources.MaterialLayout));
			}

			commands->setGraphicsState(state);
			const DrawPush push = MakePush(model, material);
			commands->setPushConstants(&push, sizeof(push));
			nvrhi::DrawArguments args;
			args.setVertexCount(static_cast<std::uint32_t>(primitive.Indices.size()));
			commands->drawIndexed(args);
		};

		if (frame.ShadowsEnabled)
		{
			for (const RenderInstance& instance : world.Instances)
			{
				if (instance.Geometry == nullptr)
					continue;
				for (const MeshPrimitive& primitive : instance.Geometry->Primitives)
					drawPrimitive(*instance.Geometry, primitive, instance.Transform * primitive.LocalToWorld, true);
			}
		}

		commands->setTextureState(resources.Shadow, nvrhi::AllSubresources, nvrhi::ResourceStates::ShaderResource);
		commands->commitBarriers();

		for (const RenderInstance& instance : world.Instances)
		{
			if (instance.Geometry == nullptr)
				continue;
			for (const MeshPrimitive& primitive : instance.Geometry->Primitives)
				drawPrimitive(*instance.Geometry, primitive, instance.Transform * primitive.LocalToWorld, false);
		}

		commands->setTextureState(resources.Depth, nvrhi::AllSubresources, nvrhi::ResourceStates::ShaderResource);
		commands->setTextureState(resources.Normal, nvrhi::AllSubresources, nvrhi::ResourceStates::ShaderResource);
		commands->commitBarriers();

		nvrhi::BindingSetDesc ssaoSet;
		ssaoSet.addItem(nvrhi::BindingSetItem::Texture_SRV(0, resources.Depth))
			.addItem(nvrhi::BindingSetItem::Texture_SRV(1, resources.Normal))
			.addItem(nvrhi::BindingSetItem::Sampler(0, resources.LinearClamp));
		nvrhi::GraphicsState ssaoState;
		ssaoState.setPipeline(resources.SsaoPipeline)
			.setFramebuffer(resources.SsaoFramebuffer)
			.addBindingSet(ssaoFrameBinding)
			.addBindingSet(device->createBindingSet(ssaoSet, resources.SsaoLayout));
		ssaoState.viewport.addViewportAndScissorRect(
			nvrhi::Viewport(static_cast<float>(frame.Width), static_cast<float>(frame.Height)));
		commands->setGraphicsState(ssaoState);
		commands->draw(nvrhi::DrawArguments().setVertexCount(3));

		commands->setTextureState(resources.Ssao, nvrhi::AllSubresources, nvrhi::ResourceStates::ShaderResource);
		commands->commitBarriers();

		const float blurPush[4] = {1.0f / static_cast<float>(frame.Width), 1.0f / static_cast<float>(frame.Height),
								   frame.AmbientOcclusion.Radius * 0.25f, 0.0f};
		nvrhi::BindingSetDesc blurSet;
		blurSet.addItem(nvrhi::BindingSetItem::Texture_SRV(0, resources.Ssao))
			.addItem(nvrhi::BindingSetItem::Texture_SRV(1, resources.Depth))
			.addItem(nvrhi::BindingSetItem::Sampler(0, resources.LinearClamp));
		nvrhi::GraphicsState blurState;
		blurState.setPipeline(resources.BlurPipeline)
			.setFramebuffer(resources.BlurFramebuffer)
			.addBindingSet(device->createBindingSet(blurSet, resources.BlurLayout));
		blurState.viewport.addViewportAndScissorRect(
			nvrhi::Viewport(static_cast<float>(frame.Width), static_cast<float>(frame.Height)));
		commands->setGraphicsState(blurState);
		commands->setPushConstants(blurPush, sizeof(blurPush));
		commands->draw(nvrhi::DrawArguments().setVertexCount(3));

		commands->setTextureState(resources.Direct, nvrhi::AllSubresources, nvrhi::ResourceStates::ShaderResource);
		commands->setTextureState(resources.Indirect, nvrhi::AllSubresources, nvrhi::ResourceStates::ShaderResource);
		commands->setTextureState(resources.SsaoBlur, nvrhi::AllSubresources, nvrhi::ResourceStates::ShaderResource);
		commands->commitBarriers();

		const float tonemapPush[4] = {frame.Hdr.Exposure, 0.0f, 0.0f, 0.0f};
		nvrhi::BindingSetDesc tonemapSet;
		tonemapSet.addItem(nvrhi::BindingSetItem::Texture_SRV(0, resources.Direct))
			.addItem(nvrhi::BindingSetItem::Texture_SRV(1, resources.Indirect))
			.addItem(nvrhi::BindingSetItem::Texture_SRV(2, resources.SsaoBlur))
			.addItem(nvrhi::BindingSetItem::Sampler(0, resources.LinearClamp));
		nvrhi::GraphicsState tonemapState;
		tonemapState.setPipeline(resources.TonemapPipeline)
			.setFramebuffer(resources.PresentFramebuffer)
			.addBindingSet(device->createBindingSet(tonemapSet, resources.TonemapLayout));
		tonemapState.viewport.addViewportAndScissorRect(
			nvrhi::Viewport(static_cast<float>(frame.Width), static_cast<float>(frame.Height)));
		commands->setGraphicsState(tonemapState);
		commands->setPushConstants(tonemapPush, sizeof(tonemapPush));
		commands->draw(nvrhi::DrawArguments().setVertexCount(3));
		if (resources.PresentReadback)
		{
			commands->setTextureState(resources.Present, nvrhi::AllSubresources, nvrhi::ResourceStates::CopySource);
			commands->copyTexture(resources.PresentReadback, nvrhi::TextureSlice(), resources.Present,
								  nvrhi::TextureSlice());
		}
		commands->close();

		device->executeCommandList(commands);
		if (m_Messages.HasError())
		{
			error = m_Messages.Text();
			return GpuSubmitStatus::Failed;
		}

		device->waitForIdle();
		if (m_Messages.HasError())
		{
			error = m_Messages.Text();
			return GpuSubmitStatus::Failed;
		}

		m_ReadbackError.clear();
		if (resources.PresentReadback)
		{
			std::size_t rowPitch = 0;
			void* mapped = device->mapStagingTexture(resources.PresentReadback, nvrhi::TextureSlice(),
													 nvrhi::CpuAccessMode::Read, &rowPitch);
			const std::size_t packed =
				static_cast<std::size_t>(frame.Width) * static_cast<std::size_t>(frame.Height) * 4;
			const std::size_t minimumPitch = static_cast<std::size_t>(frame.Width) * 4;
			if (mapped == nullptr || rowPitch < minimumPitch)
				m_ReadbackError = "Vulkan frame readback failed";
			else
			{
				m_Presented.resize(packed);
				const auto* rows = static_cast<const std::uint8_t*>(mapped);
				for (std::uint32_t y = 0; y < frame.Height; ++y)
				{
					std::memcpy(m_Presented.data() + static_cast<std::size_t>(y) * minimumPitch,
								rows + static_cast<std::size_t>(y) * rowPitch, minimumPitch);
				}
				m_PresentedWidth = frame.Width;
				m_PresentedHeight = frame.Height;
			}
			if (mapped != nullptr)
				device->unmapStagingTexture(resources.PresentReadback);
		}
		else
			m_ReadbackError = "Vulkan frame readback was not created";

		return GpuSubmitStatus::Submitted;
	}

} // namespace Tension
