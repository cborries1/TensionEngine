#include "Tension/Renderer/SceneRenderer.h"

#include "Tension/Renderer/Bounds.h"
#include "Tension/Renderer/EnvironmentBaker.h"
#include "Tension/Renderer/Readback.h"
#include "Tension/Renderer/ShaderLibrary.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <tuple>
#include <unordered_map>
#include <vector>

namespace Tension
{

	namespace
	{

		constexpr int kMaxLights = 64;
		constexpr std::uint32_t kMaxBloomMips = 6;

		// std140 layout of FrameConstants in shaders/include/common.glsl.
		struct FrameConstants
		{
			Mat4 View;
			Mat4 Projection;
			Mat4 ViewProjection;
			Mat4 InverseView;
			Mat4 InverseProjection;
			Mat4 InverseViewProjection;
			Vector4 CameraPosition;
			Vector4 ViewportSize;
			Vector4 SunDirection;
			Vector4 SunColor;
			Mat4 CascadeViewProjection[ShadowSettings::CascadeCount];
			Vector4 CascadeSplits;
			Vector4 CascadeTexelSizes;
			Vector4 ShadowParams;
			Vector4 EnvironmentParams;
			Vector4 BackgroundColor;
			Vector4 SsaoParams;
			Vector4 LightInfo;
			Vector4 Lights[kMaxLights * 4];
		};

		// The DrawConstants push block in common.glsl. Fullscreen passes that share the frame
		// layout reuse it and read their parameters from BaseColor.
		struct DrawConstants
		{
			Mat4 Model{1.0f};
			Vector4 BaseColor{1.0f};
			Vector4 EmissiveMetallic{0.0f};
			Vector4 MaterialParams{1.0f, 1.0f, 1.0f, 0.5f};
			Vector4 MaterialFlags{0.0f, 0.0f, 1.0f, 0.0f};
		};

		static_assert(sizeof(DrawConstants) == 128, "Draw constants are the guaranteed push constant size");
		static_assert(sizeof(FrameConstants) % 16 == 0, "Frame constants are whole vec4s");

		struct Vec4Constants
		{
			Vector4 Params{0.0f};
		};

		struct OutlineConstants
		{
			Vector4 TexelAndWidth{0.0f};
			Vector4 Color{0.0f};
		};

		struct GpuPrimitive
		{
			nvrhi::BufferHandle Vertices;
			nvrhi::BufferHandle Indices;
			std::uint32_t IndexCount = 0;
			std::uint32_t MaterialIndex = 0;
			Mat4 LocalToMesh{1.0f};
			Bounds LocalBounds;
		};

		struct GpuTexture
		{
			nvrhi::TextureHandle Texture;
			std::uint64_t Revision = 0;
		};

		struct GpuMesh
		{
			std::uint64_t Revision = 0;
			std::vector<GpuPrimitive> Primitives;
			// Keyed by texture index * 2 + 1 when the texture is sampled as sRGB.
			std::unordered_map<std::uint64_t, nvrhi::TextureHandle> Textures;
			// Keyed by (material index, override texture, override revision).
			std::map<std::tuple<std::uint32_t, const TextureAsset*, std::uint64_t>, nvrhi::BindingSetHandle> Materials;
		};

		struct DrawCommand
		{
			const GpuPrimitive* Primitive = nullptr;
			nvrhi::IBindingSet* Material = nullptr;
			DrawConstants Constants;
			bool DoubleSided = false;
			bool CastShadows = true;
			bool Selected = false;
			float Distance = 0.0f;
			Bounds WorldBounds;
		};

		struct Frustum
		{
			std::array<Vector4, 6> Planes{};

			static Frustum FromMatrix(const Mat4& matrix)
			{
				const Vector4 row0(matrix[0][0], matrix[1][0], matrix[2][0], matrix[3][0]);
				const Vector4 row1(matrix[0][1], matrix[1][1], matrix[2][1], matrix[3][1]);
				const Vector4 row2(matrix[0][2], matrix[1][2], matrix[2][2], matrix[3][2]);
				const Vector4 row3(matrix[0][3], matrix[1][3], matrix[2][3], matrix[3][3]);
				Frustum frustum;
				frustum.Planes = {row3 + row0, row3 - row0, row3 + row1, row3 - row1, row2, row3 - row2};
				return frustum;
			}

			// skipNear keeps casters between the light and the cascade.
			bool Intersects(const Bounds& bounds, bool skipNear = false) const
			{
				for (std::size_t index = 0; index < Planes.size(); ++index)
				{
					if (skipNear && index == 4)
						continue;
					const Vector4& plane = Planes[index];
					const Vector3 positive(plane.x >= 0.0f ? bounds.Max.x : bounds.Min.x,
										   plane.y >= 0.0f ? bounds.Max.y : bounds.Min.y,
										   plane.z >= 0.0f ? bounds.Max.z : bounds.Min.z);
					if (glm::dot(Vector3(plane), positive) + plane.w < 0.0f)
						return false;
				}
				return true;
			}
		};

		Bounds TransformBounds(const Bounds& local, const Mat4& transform)
		{
			Bounds world;
			if (!local.Valid)
				return world;
			for (int corner = 0; corner < 8; ++corner)
			{
				const Vector3 point((corner & 1) ? local.Max.x : local.Min.x, (corner & 2) ? local.Max.y : local.Min.y,
									(corner & 4) ? local.Max.z : local.Min.z);
				world.Expand(Vector3(transform * Vector4(point, 1.0f)));
			}
			return world;
		}

		nvrhi::SamplerAddressMode AddressMode(TextureWrap wrap)
		{
			switch (wrap)
			{
				case TextureWrap::ClampToEdge:
					return nvrhi::SamplerAddressMode::Clamp;
				case TextureWrap::MirroredRepeat:
					return nvrhi::SamplerAddressMode::Mirror;
				default:
					return nvrhi::SamplerAddressMode::Wrap;
			}
		}

	} // namespace

	struct SceneRenderer::Impl
	{
		nvrhi::DeviceHandle Device;
		nvrhi::CommandListHandle Commands;
		EnvironmentBaker Environment;

		nvrhi::SamplerHandle LinearClamp;
		nvrhi::SamplerHandle PointClamp;
		nvrhi::SamplerHandle ShadowCompare;
		std::map<std::tuple<int, int, int, int, int>, nvrhi::SamplerHandle> MaterialSamplers;
		nvrhi::TextureHandle White;
		nvrhi::TextureHandle WhiteSrgb;
		nvrhi::TextureHandle FlatNormal;

		nvrhi::BufferHandle FrameBuffer;
		nvrhi::InputLayoutHandle MeshInput;

		nvrhi::BindingLayoutHandle FrameLayout;
		nvrhi::BindingLayoutHandle MaterialLayout;
		nvrhi::BindingLayoutHandle LightingLayout;
		nvrhi::BindingLayoutHandle TwoTextureLayout;
		nvrhi::BindingLayoutHandle OneTextureLayout;
		nvrhi::BindingLayoutHandle BloomLayout;
		nvrhi::BindingLayoutHandle TonemapLayout;
		nvrhi::BindingLayoutHandle OutlineLayout;

		nvrhi::GraphicsPipelineHandle ShadowPipeline;
		nvrhi::GraphicsPipelineHandle PrepassPipeline[2];
		nvrhi::GraphicsPipelineHandle OpaquePipeline[2];
		nvrhi::GraphicsPipelineHandle BlendPipeline[2];
		nvrhi::GraphicsPipelineHandle MaskPipeline;
		nvrhi::GraphicsPipelineHandle SsaoPipeline;
		nvrhi::GraphicsPipelineHandle BlurPipeline;
		nvrhi::GraphicsPipelineHandle SkyPipeline;
		nvrhi::GraphicsPipelineHandle BloomDownPipeline;
		nvrhi::GraphicsPipelineHandle BloomUpPipeline;
		nvrhi::GraphicsPipelineHandle TonemapPipeline;
		nvrhi::GraphicsPipelineHandle FxaaPipeline;
		nvrhi::GraphicsPipelineHandle GridPipeline;
		nvrhi::GraphicsPipelineHandle OutlinePipeline;

		std::uint32_t Width = 0;
		std::uint32_t Height = 0;
		std::uint32_t BloomMips = 0;
		nvrhi::TextureHandle Depth;
		nvrhi::TextureHandle Normals;
		nvrhi::TextureHandle Hdr;
		nvrhi::TextureHandle Ssao;
		nvrhi::TextureHandle SsaoTemp;
		nvrhi::TextureHandle Bloom;
		nvrhi::TextureHandle Ldr;
		nvrhi::TextureHandle Output;
		nvrhi::TextureHandle Mask;
		nvrhi::FramebufferHandle PrepassFramebuffer;
		nvrhi::FramebufferHandle HdrFramebuffer;
		nvrhi::FramebufferHandle SsaoFramebuffer;
		nvrhi::FramebufferHandle SsaoTempFramebuffer;
		std::vector<nvrhi::FramebufferHandle> BloomFramebuffers;
		nvrhi::FramebufferHandle LdrFramebuffer;
		nvrhi::FramebufferHandle OutputFramebuffer;
		nvrhi::FramebufferHandle MaskFramebuffer;

		std::uint32_t ShadowResolution = 0;
		nvrhi::TextureHandle ShadowMap;
		std::array<nvrhi::FramebufferHandle, ShadowSettings::CascadeCount> ShadowFramebuffers;

		std::unordered_map<const Mesh*, GpuMesh> Meshes;
		std::unordered_map<const TextureAsset*, GpuTexture> OverrideTextures;

		std::vector<DrawCommand> Opaque;
		std::vector<DrawCommand> Transparent;
		std::vector<DrawCommand> Casters;
		RenderStats Stats;

		bool Initialize(std::string& error);
		bool CreatePipelines(std::string& error);
		void EnsureTargets(std::uint32_t width, std::uint32_t height);
		void EnsureShadowMap(std::uint32_t resolution);
		nvrhi::TextureHandle CreateTarget(std::uint32_t width, std::uint32_t height, nvrhi::Format format,
										  const char* name, std::uint32_t mips = 1, bool depth = false) const;
		nvrhi::ISampler* SamplerFor(const TextureSampler& sampler);
		nvrhi::TextureHandle UploadTexture(const Texture& texture, bool srgb);
		GpuMesh& Upload(const Mesh& mesh);
		nvrhi::IBindingSet* MaterialSet(GpuMesh& gpu, const Mesh& mesh, std::uint32_t materialIndex,
										const RenderMaterialOverride* override);
		void BuildDrawLists(const RenderScene& scene, const Frustum& frustum);
		void Draw(const DrawCommand& command, nvrhi::IGraphicsPipeline* pipeline, nvrhi::IFramebuffer* framebuffer,
				  nvrhi::IBindingSet* frameSet, nvrhi::IBindingSet* lightingSet, std::uint32_t viewportWidth,
				  std::uint32_t viewportHeight, const DrawConstants& constants);
		void Fullscreen(nvrhi::IGraphicsPipeline* pipeline, nvrhi::IFramebuffer* framebuffer,
						std::initializer_list<nvrhi::IBindingSet*> sets, const void* constants, std::size_t bytes,
						std::uint32_t width, std::uint32_t height);
		void Render(const RenderScene& scene, std::uint32_t width, std::uint32_t height);
	};

	bool SceneRenderer::Impl::Initialize(std::string& error)
	{
		Commands = Device->createCommandList();
		if (!Environment.Initialize(Device, error))
			return false;

		nvrhi::SamplerDesc linear;
		linear.setAllFilters(true).setAllAddressModes(nvrhi::SamplerAddressMode::Clamp);
		LinearClamp = Device->createSampler(linear);
		nvrhi::SamplerDesc point;
		point.setAllFilters(false).setAllAddressModes(nvrhi::SamplerAddressMode::Clamp);
		PointClamp = Device->createSampler(point);
		nvrhi::SamplerDesc compare;
		compare.setAllFilters(true)
			.setAllAddressModes(nvrhi::SamplerAddressMode::Border)
			.setBorderColor(nvrhi::Color(1.0f))
			.setReductionType(nvrhi::SamplerReductionType::Comparison);
		ShadowCompare = Device->createSampler(compare);

		const auto solid = [&](std::uint8_t r, std::uint8_t g, std::uint8_t b, nvrhi::Format format, const char* name)
		{
			nvrhi::TextureDesc desc;
			desc.setWidth(1)
				.setHeight(1)
				.setFormat(format)
				.setDebugName(name)
				.setInitialState(nvrhi::ResourceStates::ShaderResource)
				.setKeepInitialState(true);
			nvrhi::TextureHandle texture = Device->createTexture(desc);
			const std::uint8_t pixel[4] = {r, g, b, 255};
			Commands->writeTexture(texture, 0, 0, pixel, 4);
			return texture;
		};
		Commands->open();
		White = solid(255, 255, 255, nvrhi::Format::RGBA8_UNORM, "White");
		WhiteSrgb = solid(255, 255, 255, nvrhi::Format::SRGBA8_UNORM, "WhiteSrgb");
		FlatNormal = solid(128, 128, 255, nvrhi::Format::RGBA8_UNORM, "FlatNormal");
		Commands->close();
		Device->executeCommandList(Commands);

		nvrhi::BufferDesc frame;
		frame.setByteSize(sizeof(FrameConstants))
			.setIsConstantBuffer(true)
			.setDebugName("FrameConstants")
			.setInitialState(nvrhi::ResourceStates::ConstantBuffer)
			.setKeepInitialState(true);
		FrameBuffer = Device->createBuffer(frame);

		return CreatePipelines(error);
	}

	bool SceneRenderer::Impl::CreatePipelines(std::string& error)
	{
		const nvrhi::ShaderHandle meshVertex = TN_CREATE_SHADER(Device, Vertex, mesh_vert);
		const nvrhi::ShaderHandle shadowVertex = TN_CREATE_SHADER(Device, Vertex, shadow_vert);
		const nvrhi::ShaderHandle shadowPixel = TN_CREATE_SHADER(Device, Pixel, shadow_frag);
		const nvrhi::ShaderHandle prepassPixel = TN_CREATE_SHADER(Device, Pixel, prepass_frag);
		const nvrhi::ShaderHandle forwardPixel = TN_CREATE_SHADER(Device, Pixel, forward_frag);
		const nvrhi::ShaderHandle maskPixel = TN_CREATE_SHADER(Device, Pixel, mask_frag);
		const nvrhi::ShaderHandle fullscreen = TN_CREATE_SHADER(Device, Vertex, fullscreen_vert);
		const nvrhi::ShaderHandle ssaoPixel = TN_CREATE_SHADER(Device, Pixel, ssao_frag);
		const nvrhi::ShaderHandle blurPixel = TN_CREATE_SHADER(Device, Pixel, blur_frag);
		const nvrhi::ShaderHandle skyVertex = TN_CREATE_SHADER(Device, Vertex, sky_vert);
		const nvrhi::ShaderHandle skyPixel = TN_CREATE_SHADER(Device, Pixel, sky_frag);
		const nvrhi::ShaderHandle bloomDown = TN_CREATE_SHADER(Device, Pixel, bloom_down_frag);
		const nvrhi::ShaderHandle bloomUp = TN_CREATE_SHADER(Device, Pixel, bloom_up_frag);
		const nvrhi::ShaderHandle tonemap = TN_CREATE_SHADER(Device, Pixel, tonemap_frag);
		const nvrhi::ShaderHandle fxaa = TN_CREATE_SHADER(Device, Pixel, fxaa_frag);
		const nvrhi::ShaderHandle grid = TN_CREATE_SHADER(Device, Pixel, grid_frag);
		const nvrhi::ShaderHandle outline = TN_CREATE_SHADER(Device, Pixel, outline_frag);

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
		MeshInput = Device->createInputLayout(attributes, 4);

		nvrhi::BindingLayoutDesc frameLayout;
		// Each layout is its own descriptor set: frame 0, material or pass resources 1, lighting 2.
		frameLayout.setVisibility(nvrhi::ShaderType::AllGraphics)
			.setRegisterSpace(0)
			.setRegisterSpaceIsDescriptorSet(true)
			.addItem(nvrhi::BindingLayoutItem::ConstantBuffer(0))
			.addItem(nvrhi::BindingLayoutItem::PushConstants(1, sizeof(DrawConstants)));
		FrameLayout = Device->createBindingLayout(frameLayout);

		nvrhi::BindingLayoutDesc materialLayout;
		materialLayout.setVisibility(nvrhi::ShaderType::Pixel)
			.setRegisterSpace(1)
			.setRegisterSpaceIsDescriptorSet(true);
		for (std::uint32_t slot = 0; slot < 5; ++slot)
			materialLayout.addItem(nvrhi::BindingLayoutItem::Texture_SRV(slot));
		materialLayout.addItem(nvrhi::BindingLayoutItem::Sampler(0));
		MaterialLayout = Device->createBindingLayout(materialLayout);

		nvrhi::BindingLayoutDesc lightingLayout;
		lightingLayout.setVisibility(nvrhi::ShaderType::Pixel)
			.setRegisterSpace(2)
			.setRegisterSpaceIsDescriptorSet(true);
		for (std::uint32_t slot = 0; slot < 5; ++slot)
			lightingLayout.addItem(nvrhi::BindingLayoutItem::Texture_SRV(slot));
		lightingLayout.addItem(nvrhi::BindingLayoutItem::Sampler(0)).addItem(nvrhi::BindingLayoutItem::Sampler(1));
		LightingLayout = Device->createBindingLayout(lightingLayout);

		nvrhi::BindingLayoutDesc twoTexture;
		twoTexture.setVisibility(nvrhi::ShaderType::Pixel)
			.setRegisterSpace(1)
			.setRegisterSpaceIsDescriptorSet(true)
			.addItem(nvrhi::BindingLayoutItem::Texture_SRV(0))
			.addItem(nvrhi::BindingLayoutItem::Texture_SRV(1))
			.addItem(nvrhi::BindingLayoutItem::Sampler(0));
		TwoTextureLayout = Device->createBindingLayout(twoTexture);

		nvrhi::BindingLayoutDesc oneTexture;
		oneTexture.setVisibility(nvrhi::ShaderType::Pixel)
			.setRegisterSpace(1)
			.setRegisterSpaceIsDescriptorSet(true)
			.addItem(nvrhi::BindingLayoutItem::Texture_SRV(0))
			.addItem(nvrhi::BindingLayoutItem::Sampler(0));
		OneTextureLayout = Device->createBindingLayout(oneTexture);

		nvrhi::BindingLayoutDesc bloom;
		bloom.setVisibility(nvrhi::ShaderType::Pixel)
			.addItem(nvrhi::BindingLayoutItem::Texture_SRV(0))
			.addItem(nvrhi::BindingLayoutItem::Sampler(0))
			.addItem(nvrhi::BindingLayoutItem::PushConstants(0, sizeof(Vec4Constants)));
		BloomLayout = Device->createBindingLayout(bloom);

		nvrhi::BindingLayoutDesc tonemapLayout;
		tonemapLayout.setVisibility(nvrhi::ShaderType::Pixel)
			.addItem(nvrhi::BindingLayoutItem::Texture_SRV(0))
			.addItem(nvrhi::BindingLayoutItem::Texture_SRV(1))
			.addItem(nvrhi::BindingLayoutItem::Sampler(0))
			.addItem(nvrhi::BindingLayoutItem::PushConstants(0, sizeof(Vec4Constants)));
		TonemapLayout = Device->createBindingLayout(tonemapLayout);

		nvrhi::BindingLayoutDesc outlineLayout;
		outlineLayout.setVisibility(nvrhi::ShaderType::Pixel)
			.addItem(nvrhi::BindingLayoutItem::Texture_SRV(0))
			.addItem(nvrhi::BindingLayoutItem::Sampler(0))
			.addItem(nvrhi::BindingLayoutItem::PushConstants(0, sizeof(OutlineConstants)));
		OutlineLayout = Device->createBindingLayout(outlineLayout);

		nvrhi::FramebufferInfo shadowInfo;
		shadowInfo.setDepthFormat(nvrhi::Format::D32);
		nvrhi::FramebufferInfo prepassInfo;
		prepassInfo.addColorFormat(nvrhi::Format::RGBA16_FLOAT).setDepthFormat(nvrhi::Format::D32);
		nvrhi::FramebufferInfo hdrInfo;
		hdrInfo.addColorFormat(nvrhi::Format::RGBA16_FLOAT).setDepthFormat(nvrhi::Format::D32);
		nvrhi::FramebufferInfo r8Info;
		r8Info.addColorFormat(nvrhi::Format::R8_UNORM);
		nvrhi::FramebufferInfo bloomInfo;
		bloomInfo.addColorFormat(nvrhi::Format::R11G11B10_FLOAT);
		nvrhi::FramebufferInfo ldrInfo;
		ldrInfo.addColorFormat(nvrhi::Format::RGBA8_UNORM);

		struct PipelineOptions
		{
			nvrhi::IShader* Vertex = nullptr;
			nvrhi::IShader* Pixel = nullptr;
			std::vector<nvrhi::IBindingLayout*> Layouts;
			bool MeshInputLayout = false;
			nvrhi::RasterCullMode Cull = nvrhi::RasterCullMode::None;
			bool DepthTest = false;
			bool DepthWrite = false;
			nvrhi::ComparisonFunc DepthFunc = nvrhi::ComparisonFunc::LessOrEqual;
			int Blend = 0; // 0 none, 1 alpha, 2 additive
			bool DepthBias = false;
		};

		const auto build = [&](const PipelineOptions& options, const nvrhi::FramebufferInfo& info)
		{
			nvrhi::GraphicsPipelineDesc desc;
			desc.setPrimType(nvrhi::PrimitiveType::TriangleList).setVertexShader(options.Vertex);
			if (options.Pixel != nullptr)
				desc.setPixelShader(options.Pixel);
			for (nvrhi::IBindingLayout* layout : options.Layouts)
				desc.addBindingLayout(layout);
			if (options.MeshInputLayout)
				desc.setInputLayout(MeshInput);
			desc.renderState.rasterState.setCullMode(options.Cull).setFrontCounterClockwise(true).enableDepthClip();
			if (options.DepthBias)
				desc.renderState.rasterState.setSlopeScaleDepthBias(1.5f).setDepthBiasClamp(0.01f);
			if (options.DepthTest)
				desc.renderState.depthStencilState.enableDepthTest().setDepthFunc(options.DepthFunc);
			else
				desc.renderState.depthStencilState.disableDepthTest();
			if (options.DepthWrite)
				desc.renderState.depthStencilState.enableDepthWrite();
			else
				desc.renderState.depthStencilState.disableDepthWrite();

			nvrhi::BlendState::RenderTarget& target = desc.renderState.blendState.targets[0];
			if (options.Blend == 1)
				target.enableBlend()
					.setSrcBlend(nvrhi::BlendFactor::SrcAlpha)
					.setDestBlend(nvrhi::BlendFactor::InvSrcAlpha)
					.setSrcBlendAlpha(nvrhi::BlendFactor::One)
					.setDestBlendAlpha(nvrhi::BlendFactor::InvSrcAlpha);
			else if (options.Blend == 2)
				target.enableBlend()
					.setSrcBlend(nvrhi::BlendFactor::One)
					.setDestBlend(nvrhi::BlendFactor::One)
					.setSrcBlendAlpha(nvrhi::BlendFactor::One)
					.setDestBlendAlpha(nvrhi::BlendFactor::One);
			return Device->createGraphicsPipeline(desc, info);
		};

		PipelineOptions options;
		options.Vertex = shadowVertex;
		options.Pixel = shadowPixel;
		options.Layouts = {FrameLayout, MaterialLayout};
		options.MeshInputLayout = true;
		options.DepthTest = true;
		options.DepthWrite = true;
		options.DepthFunc = nvrhi::ComparisonFunc::Less;
		options.DepthBias = true;
		ShadowPipeline = build(options, shadowInfo);

		for (int doubleSided = 0; doubleSided < 2; ++doubleSided)
		{
			const nvrhi::RasterCullMode cull =
				doubleSided != 0 ? nvrhi::RasterCullMode::None : nvrhi::RasterCullMode::Back;
			PipelineOptions prepass;
			prepass.Vertex = meshVertex;
			prepass.Pixel = prepassPixel;
			prepass.Layouts = {FrameLayout, MaterialLayout};
			prepass.MeshInputLayout = true;
			prepass.Cull = cull;
			prepass.DepthTest = true;
			prepass.DepthWrite = true;
			prepass.DepthFunc = nvrhi::ComparisonFunc::Less;
			PrepassPipeline[doubleSided] = build(prepass, prepassInfo);

			PipelineOptions opaque = prepass;
			opaque.Pixel = forwardPixel;
			opaque.Layouts = {FrameLayout, MaterialLayout, LightingLayout};
			opaque.DepthWrite = false;
			opaque.DepthFunc = nvrhi::ComparisonFunc::LessOrEqual;
			OpaquePipeline[doubleSided] = build(opaque, hdrInfo);

			PipelineOptions blend = opaque;
			blend.DepthFunc = nvrhi::ComparisonFunc::Less;
			blend.Blend = 1;
			BlendPipeline[doubleSided] = build(blend, hdrInfo);
		}

		PipelineOptions mask;
		mask.Vertex = meshVertex;
		mask.Pixel = maskPixel;
		mask.Layouts = {FrameLayout};
		mask.MeshInputLayout = true;
		MaskPipeline = build(mask, r8Info);

		PipelineOptions ssao;
		ssao.Vertex = fullscreen;
		ssao.Pixel = ssaoPixel;
		ssao.Layouts = {FrameLayout, TwoTextureLayout};
		SsaoPipeline = build(ssao, r8Info);
		ssao.Pixel = blurPixel;
		BlurPipeline = build(ssao, r8Info);

		PipelineOptions sky;
		sky.Vertex = skyVertex;
		sky.Pixel = skyPixel;
		sky.Layouts = {FrameLayout, OneTextureLayout};
		sky.DepthTest = true;
		sky.DepthFunc = nvrhi::ComparisonFunc::LessOrEqual;
		SkyPipeline = build(sky, hdrInfo);

		PipelineOptions post;
		post.Vertex = fullscreen;
		post.Pixel = bloomDown;
		post.Layouts = {BloomLayout};
		BloomDownPipeline = build(post, bloomInfo);
		post.Pixel = bloomUp;
		post.Blend = 2;
		BloomUpPipeline = build(post, bloomInfo);

		post.Pixel = tonemap;
		post.Layouts = {TonemapLayout};
		post.Blend = 0;
		TonemapPipeline = build(post, ldrInfo);

		post.Pixel = fxaa;
		post.Layouts = {BloomLayout};
		FxaaPipeline = build(post, ldrInfo);

		PipelineOptions gridOptions;
		gridOptions.Vertex = fullscreen;
		gridOptions.Pixel = grid;
		gridOptions.Layouts = {FrameLayout, OneTextureLayout};
		gridOptions.Blend = 1;
		GridPipeline = build(gridOptions, ldrInfo);

		post.Pixel = outline;
		post.Layouts = {OutlineLayout};
		post.Blend = 1;
		OutlinePipeline = build(post, ldrInfo);

		const nvrhi::IGraphicsPipeline* all[] = {
			ShadowPipeline,	  PrepassPipeline[0], PrepassPipeline[1], OpaquePipeline[0], OpaquePipeline[1],
			BlendPipeline[0], BlendPipeline[1],	  MaskPipeline,		  SsaoPipeline,		 BlurPipeline,
			SkyPipeline,	  BloomDownPipeline,  BloomUpPipeline,	  TonemapPipeline,	 FxaaPipeline,
			GridPipeline,	  OutlinePipeline};
		for (const nvrhi::IGraphicsPipeline* pipeline : all)
		{
			if (pipeline == nullptr)
			{
				error = "Scene renderer pipelines failed to build";
				return false;
			}
		}
		return true;
	}

	nvrhi::TextureHandle SceneRenderer::Impl::CreateTarget(std::uint32_t width, std::uint32_t height,
														   nvrhi::Format format, const char* name, std::uint32_t mips,
														   bool depth) const
	{
		nvrhi::TextureDesc desc;
		desc.setWidth(width)
			.setHeight(height)
			.setMipLevels(mips)
			.setFormat(format)
			.setIsRenderTarget(true)
			.setDebugName(name)
			.setInitialState(depth ? nvrhi::ResourceStates::DepthWrite : nvrhi::ResourceStates::ShaderResource)
			.setKeepInitialState(true)
			.setClearValue(depth ? nvrhi::Color(1.0f) : nvrhi::Color(0.0f));
		desc.useClearValue = true;
		return Device->createTexture(desc);
	}

	void SceneRenderer::Impl::EnsureTargets(std::uint32_t width, std::uint32_t height)
	{
		if (width == Width && height == Height && Output)
			return;

		Width = width;
		Height = height;
		Depth = CreateTarget(width, height, nvrhi::Format::D32, "SceneDepth", 1, true);
		Normals = CreateTarget(width, height, nvrhi::Format::RGBA16_FLOAT, "SceneNormals");
		Hdr = CreateTarget(width, height, nvrhi::Format::RGBA16_FLOAT, "SceneHdr");
		Ssao = CreateTarget(width, height, nvrhi::Format::R8_UNORM, "Ssao");
		SsaoTemp = CreateTarget(width, height, nvrhi::Format::R8_UNORM, "SsaoTemp");
		Ldr = CreateTarget(width, height, nvrhi::Format::RGBA8_UNORM, "SceneLdr");
		Output = CreateTarget(width, height, nvrhi::Format::RGBA8_UNORM, "SceneOutput");
		Mask = CreateTarget(width, height, nvrhi::Format::R8_UNORM, "SelectionMask");

		const std::uint32_t bloomWidth = std::max(width / 2, 1u);
		const std::uint32_t bloomHeight = std::max(height / 2, 1u);
		BloomMips = 1;
		while (BloomMips < kMaxBloomMips && (bloomWidth >> BloomMips) >= 4 && (bloomHeight >> BloomMips) >= 4)
			++BloomMips;
		Bloom = CreateTarget(bloomWidth, bloomHeight, nvrhi::Format::R11G11B10_FLOAT, "Bloom", BloomMips);

		PrepassFramebuffer =
			Device->createFramebuffer(nvrhi::FramebufferDesc().addColorAttachment(Normals).setDepthAttachment(Depth));
		HdrFramebuffer =
			Device->createFramebuffer(nvrhi::FramebufferDesc().addColorAttachment(Hdr).setDepthAttachment(Depth));
		SsaoFramebuffer = Device->createFramebuffer(nvrhi::FramebufferDesc().addColorAttachment(Ssao));
		SsaoTempFramebuffer = Device->createFramebuffer(nvrhi::FramebufferDesc().addColorAttachment(SsaoTemp));
		LdrFramebuffer = Device->createFramebuffer(nvrhi::FramebufferDesc().addColorAttachment(Ldr));
		OutputFramebuffer = Device->createFramebuffer(nvrhi::FramebufferDesc().addColorAttachment(Output));
		MaskFramebuffer = Device->createFramebuffer(nvrhi::FramebufferDesc().addColorAttachment(Mask));
		BloomFramebuffers.clear();
		for (std::uint32_t mip = 0; mip < BloomMips; ++mip)
		{
			nvrhi::FramebufferAttachment attachment;
			attachment.setTexture(Bloom).setSubresources(nvrhi::TextureSubresourceSet(mip, 1, 0, 1));
			BloomFramebuffers.push_back(
				Device->createFramebuffer(nvrhi::FramebufferDesc().addColorAttachment(attachment)));
		}
	}

	void SceneRenderer::Impl::EnsureShadowMap(std::uint32_t resolution)
	{
		if (resolution == ShadowResolution && ShadowMap)
			return;

		ShadowResolution = resolution;
		nvrhi::TextureDesc desc;
		desc.setWidth(resolution)
			.setHeight(resolution)
			.setArraySize(ShadowSettings::CascadeCount)
			.setDimension(nvrhi::TextureDimension::Texture2DArray)
			.setFormat(nvrhi::Format::D32)
			.setIsRenderTarget(true)
			.setDebugName("ShadowCascades")
			.setInitialState(nvrhi::ResourceStates::ShaderResource)
			.setKeepInitialState(true)
			.setClearValue(nvrhi::Color(1.0f));
		desc.useClearValue = true;
		ShadowMap = Device->createTexture(desc);
		for (std::uint32_t cascade = 0; cascade < ShadowSettings::CascadeCount; ++cascade)
		{
			nvrhi::FramebufferAttachment attachment;
			attachment.setTexture(ShadowMap).setSubresources(nvrhi::TextureSubresourceSet(0, 1, cascade, 1));
			ShadowFramebuffers[cascade] =
				Device->createFramebuffer(nvrhi::FramebufferDesc().setDepthAttachment(attachment));
		}
	}

	nvrhi::ISampler* SceneRenderer::Impl::SamplerFor(const TextureSampler& sampler)
	{
		const auto key = std::make_tuple(static_cast<int>(sampler.Minification),
										 static_cast<int>(sampler.Magnification), sampler.MipLinear ? 1 : 0,
										 static_cast<int>(sampler.WrapU), static_cast<int>(sampler.WrapV));
		auto found = MaterialSamplers.find(key);
		if (found != MaterialSamplers.end())
			return found->second;

		nvrhi::SamplerDesc desc;
		desc.setMinFilter(sampler.Minification == TextureFilter::Linear)
			.setMagFilter(sampler.Magnification == TextureFilter::Linear)
			.setMipFilter(sampler.MipLinear)
			.setAddressU(AddressMode(sampler.WrapU))
			.setAddressV(AddressMode(sampler.WrapV))
			.setAddressW(nvrhi::SamplerAddressMode::Wrap);
		if (sampler.Minification == TextureFilter::Linear)
			desc.setMaxAnisotropy(16.0f);
		nvrhi::SamplerHandle handle = Device->createSampler(desc);
		MaterialSamplers[key] = handle;
		return handle;
	}

	nvrhi::TextureHandle SceneRenderer::Impl::UploadTexture(const Texture& texture, bool srgb)
	{
		if (texture.IsEmpty() || texture.Base().IsFloat())
			return nullptr;

		const Image& base = texture.Base();
		nvrhi::TextureDesc desc;
		desc.setWidth(static_cast<std::uint32_t>(base.Width()))
			.setHeight(static_cast<std::uint32_t>(base.Height()))
			.setMipLevels(static_cast<std::uint32_t>(texture.Mips.size()))
			.setFormat(srgb ? nvrhi::Format::SRGBA8_UNORM : nvrhi::Format::RGBA8_UNORM)
			.setDebugName(texture.Name.empty() ? "MaterialTexture" : texture.Name)
			.setInitialState(nvrhi::ResourceStates::ShaderResource)
			.setKeepInitialState(true);
		nvrhi::TextureHandle handle = Device->createTexture(desc);
		for (std::uint32_t mip = 0; mip < texture.Mips.size(); ++mip)
		{
			const Image& level = texture.Mips[mip];
			Commands->writeTexture(handle, 0, mip, level.Rgba8(), static_cast<std::size_t>(level.Width()) * 4);
		}
		return handle;
	}

	GpuMesh& SceneRenderer::Impl::Upload(const Mesh& mesh)
	{
		GpuMesh& gpu = Meshes[&mesh];
		if (gpu.Revision == mesh.Revision && !gpu.Primitives.empty())
			return gpu;

		gpu = GpuMesh{};
		gpu.Revision = mesh.Revision;
		for (const MeshPrimitive& primitive : mesh.Primitives)
		{
			if (primitive.Vertices.empty() || primitive.Indices.empty())
				continue;

			GpuPrimitive uploaded;
			nvrhi::BufferDesc vertices;
			vertices.setByteSize(primitive.Vertices.size() * sizeof(MeshVertex))
				.setIsVertexBuffer(true)
				.setDebugName(mesh.Name.empty() ? "MeshVertices" : mesh.Name)
				.setInitialState(nvrhi::ResourceStates::VertexBuffer)
				.setKeepInitialState(true);
			uploaded.Vertices = Device->createBuffer(vertices);
			Commands->writeBuffer(uploaded.Vertices, primitive.Vertices.data(), vertices.byteSize);

			nvrhi::BufferDesc indices;
			indices.setByteSize(primitive.Indices.size() * sizeof(std::uint32_t))
				.setIsIndexBuffer(true)
				.setDebugName(mesh.Name.empty() ? "MeshIndices" : mesh.Name)
				.setInitialState(nvrhi::ResourceStates::IndexBuffer)
				.setKeepInitialState(true);
			uploaded.Indices = Device->createBuffer(indices);
			Commands->writeBuffer(uploaded.Indices, primitive.Indices.data(), indices.byteSize);

			uploaded.IndexCount = static_cast<std::uint32_t>(primitive.Indices.size());
			uploaded.MaterialIndex = primitive.MaterialIndex;
			uploaded.LocalToMesh = primitive.LocalToWorld;
			for (const MeshVertex& vertex : primitive.Vertices)
				uploaded.LocalBounds.Expand(vertex.Position);
			gpu.Primitives.push_back(std::move(uploaded));
		}
		return gpu;
	}

	nvrhi::IBindingSet* SceneRenderer::Impl::MaterialSet(GpuMesh& gpu, const Mesh& mesh, std::uint32_t materialIndex,
														 const RenderMaterialOverride* override)
	{
		const TextureAsset* overrideTexture = override != nullptr ? override->BaseColorTexture : nullptr;
		const std::uint64_t overrideRevision = overrideTexture != nullptr ? overrideTexture->Revision : 0;
		const auto key = std::make_tuple(materialIndex, overrideTexture, overrideRevision);
		auto found = gpu.Materials.find(key);
		if (found != gpu.Materials.end())
			return found->second;

		const PbrMaterial material =
			materialIndex < mesh.Materials.size() ? mesh.Materials[materialIndex] : PbrMaterial{};
		const auto meshTexture = [&](int index, bool srgb, nvrhi::ITexture* fallback) -> nvrhi::ITexture*
		{
			if (index < 0 || static_cast<std::size_t>(index) >= mesh.Textures.size())
				return fallback;
			const std::uint64_t textureKey = static_cast<std::uint64_t>(index) * 2 + (srgb ? 1 : 0);
			auto cached = gpu.Textures.find(textureKey);
			if (cached == gpu.Textures.end())
				cached = gpu.Textures
							 .emplace(textureKey, UploadTexture(mesh.Textures[static_cast<std::size_t>(index)], srgb))
							 .first;
			return cached->second ? cached->second.Get() : fallback;
		};

		nvrhi::ITexture* baseColor = meshTexture(material.BaseColorTexture, true, WhiteSrgb);
		TextureSampler sampler =
			material.BaseColorTexture >= 0 && static_cast<std::size_t>(material.BaseColorTexture) < mesh.Textures.size()
				? mesh.Textures[static_cast<std::size_t>(material.BaseColorTexture)].Sampler
				: TextureSampler{};
		if (overrideTexture != nullptr)
		{
			GpuTexture& cached = OverrideTextures[overrideTexture];
			if (cached.Revision != overrideRevision || !cached.Texture)
			{
				cached.Texture = UploadTexture(overrideTexture->Pixels, true);
				cached.Revision = overrideRevision;
			}
			if (cached.Texture)
			{
				baseColor = cached.Texture;
				sampler = overrideTexture->Pixels.Sampler;
			}
		}

		nvrhi::BindingSetDesc desc;
		desc.addItem(nvrhi::BindingSetItem::Texture_SRV(0, baseColor))
			.addItem(
				nvrhi::BindingSetItem::Texture_SRV(1, meshTexture(material.MetallicRoughnessTexture, false, White)))
			.addItem(nvrhi::BindingSetItem::Texture_SRV(2, meshTexture(material.NormalTexture, false, FlatNormal)))
			.addItem(nvrhi::BindingSetItem::Texture_SRV(3, meshTexture(material.OcclusionTexture, false, White)))
			.addItem(nvrhi::BindingSetItem::Texture_SRV(4, meshTexture(material.EmissiveTexture, true, WhiteSrgb)))
			.addItem(nvrhi::BindingSetItem::Sampler(0, SamplerFor(sampler)));
		nvrhi::BindingSetHandle set = Device->createBindingSet(desc, MaterialLayout);
		gpu.Materials[key] = set;
		return set;
	}

	void SceneRenderer::Impl::BuildDrawLists(const RenderScene& scene, const Frustum& frustum)
	{
		Opaque.clear();
		Transparent.clear();
		Casters.clear();
		Stats = RenderStats{};

		for (const RenderItem& item : scene.Items)
		{
			if (item.Geometry == nullptr)
				continue;

			const Mesh& mesh = *item.Geometry;
			GpuMesh& gpu = Upload(mesh);
			for (const GpuPrimitive& primitive : gpu.Primitives)
			{
				const Mat4 model = item.Transform * primitive.LocalToMesh;
				const PbrMaterial material = primitive.MaterialIndex < mesh.Materials.size()
												 ? mesh.Materials[primitive.MaterialIndex]
												 : PbrMaterial{};

				DrawCommand command;
				command.Primitive = &primitive;
				command.Material =
					MaterialSet(gpu, mesh, primitive.MaterialIndex, item.HasOverride ? &item.Override : nullptr);
				command.DoubleSided = material.DoubleSided;
				command.CastShadows = item.CastShadows && material.Alpha != AlphaMode::Blend;
				command.Selected = item.Selected;
				command.WorldBounds = TransformBounds(primitive.LocalBounds, model);

				DrawConstants& constants = command.Constants;
				constants.Model = model;
				constants.BaseColor = material.BaseColorFactor;
				constants.EmissiveMetallic = Vector4(material.EmissiveFactor, material.MetallicFactor);
				constants.MaterialParams = Vector4(material.RoughnessFactor, material.NormalScale,
												   material.OcclusionStrength, material.AlphaCutoff);
				float alphaMode = material.Alpha == AlphaMode::Blend  ? 2.0f
								  : material.Alpha == AlphaMode::Mask ? 1.0f
																	  : 0.0f;
				bool unlit = material.Unlit;
				float uvScale = 1.0f;
				if (item.HasOverride)
				{
					constants.BaseColor = item.Override.BaseColor;
					constants.EmissiveMetallic = Vector4(item.Override.Emissive, item.Override.Metallic);
					constants.MaterialParams.x = item.Override.Roughness;
					unlit = unlit || item.Override.Unlit;
					uvScale = item.Override.UvScale;
					if (item.Override.BaseColor.a < 0.999f && alphaMode == 0.0f)
						alphaMode = 2.0f;
				}
				constants.MaterialFlags = Vector4(alphaMode, unlit ? 1.0f : 0.0f, uvScale, 0.0f);
				command.CastShadows = command.CastShadows && alphaMode != 2.0f;

				if (command.CastShadows)
					Casters.push_back(command);

				if (!frustum.Intersects(command.WorldBounds))
				{
					++Stats.CulledItems;
					continue;
				}

				++Stats.VisibleItems;
				command.Distance = glm::length(command.WorldBounds.Center() - scene.Camera.Position);
				if (alphaMode == 2.0f)
					Transparent.push_back(command);
				else
					Opaque.push_back(command);
			}
		}

		// Front to back reduces overdraw in the prepass. Transparent surfaces blend back to front.
		std::sort(Opaque.begin(), Opaque.end(),
				  [](const DrawCommand& a, const DrawCommand& b) { return a.Distance < b.Distance; });
		std::sort(Transparent.begin(), Transparent.end(),
				  [](const DrawCommand& a, const DrawCommand& b) { return a.Distance > b.Distance; });
	}

	void SceneRenderer::Impl::Draw(const DrawCommand& command, nvrhi::IGraphicsPipeline* pipeline,
								   nvrhi::IFramebuffer* framebuffer, nvrhi::IBindingSet* frameSet,
								   nvrhi::IBindingSet* lightingSet, std::uint32_t viewportWidth,
								   std::uint32_t viewportHeight, const DrawConstants& constants)
	{
		nvrhi::GraphicsState state;
		state.setPipeline(pipeline).setFramebuffer(framebuffer).addBindingSet(frameSet);
		if (pipeline != MaskPipeline)
			state.addBindingSet(command.Material);
		if (lightingSet != nullptr)
			state.addBindingSet(lightingSet);
		state.addVertexBuffer(nvrhi::VertexBufferBinding().setBuffer(command.Primitive->Vertices).setSlot(0))
			.setIndexBuffer(
				nvrhi::IndexBufferBinding().setBuffer(command.Primitive->Indices).setFormat(nvrhi::Format::R32_UINT));
		state.viewport.addViewportAndScissorRect(
			nvrhi::Viewport(static_cast<float>(viewportWidth), static_cast<float>(viewportHeight)));
		Commands->setGraphicsState(state);
		Commands->setPushConstants(&constants, sizeof(constants));
		Commands->drawIndexed(nvrhi::DrawArguments().setVertexCount(command.Primitive->IndexCount));
		++Stats.DrawCalls;
		Stats.Triangles += command.Primitive->IndexCount / 3;
	}

	void SceneRenderer::Impl::Fullscreen(nvrhi::IGraphicsPipeline* pipeline, nvrhi::IFramebuffer* framebuffer,
										 std::initializer_list<nvrhi::IBindingSet*> sets, const void* constants,
										 std::size_t bytes, std::uint32_t width, std::uint32_t height)
	{
		nvrhi::GraphicsState state;
		state.setPipeline(pipeline).setFramebuffer(framebuffer);
		for (nvrhi::IBindingSet* set : sets)
			state.addBindingSet(set);
		state.viewport.addViewportAndScissorRect(
			nvrhi::Viewport(static_cast<float>(width), static_cast<float>(height)));
		Commands->setGraphicsState(state);
		if (constants != nullptr)
			Commands->setPushConstants(constants, bytes);
		Commands->draw(nvrhi::DrawArguments().setVertexCount(3));
		++Stats.DrawCalls;
	}

	void SceneRenderer::Impl::Render(const RenderScene& scene, std::uint32_t width, std::uint32_t height)
	{
		width = std::max(width, 1u);
		height = std::max(height, 1u);
		const std::uint32_t shadowResolution = std::clamp(scene.Shadows.Resolution, 256u, 8192u);

		Commands->open();
		EnsureTargets(width, height);
		EnsureShadowMap(shadowResolution);
		Environment.Update(Commands, scene.Environment, scene.Sun, scene.HasSun);

		const RenderView& camera = scene.Camera;
		// NVRHI flips the Vulkan viewport so clip-space +Y is up, so the projection is used as is.
		const Mat4 projection = camera.Projection;
		const Mat4 viewProjection = projection * camera.View;
		const bool sunShadows = scene.HasSun && scene.Sun.CastShadows && scene.Sun.Intensity > 0.0f;

		FrameConstants frame{};
		frame.View = camera.View;
		frame.Projection = projection;
		frame.ViewProjection = viewProjection;
		frame.InverseView = glm::inverse(camera.View);
		frame.InverseProjection = glm::inverse(projection);
		frame.InverseViewProjection = glm::inverse(viewProjection);
		frame.CameraPosition = Vector4(camera.Position, scene.Time);
		frame.ViewportSize = Vector4(static_cast<float>(width), static_cast<float>(height),
									 1.0f / static_cast<float>(width), 1.0f / static_cast<float>(height));
		const Vector3 sunDirection = glm::length(scene.Sun.Direction) > 1.0e-6f ? glm::normalize(scene.Sun.Direction)
																				: Vector3(0.0f, -1.0f, 0.0f);
		frame.SunDirection = Vector4(sunDirection, scene.HasSun ? scene.Sun.Intensity : 0.0f);
		frame.SunColor = Vector4(scene.Sun.Color, sunShadows ? 1.0f : 0.0f);

		const ShadowCascades cascades =
			ComputeShadowCascades(camera.View, camera.FovY, static_cast<float>(width) / static_cast<float>(height),
								  camera.NearPlane, camera.FarPlane, sunDirection, scene.Shadows);
		for (int index = 0; index < ShadowSettings::CascadeCount; ++index)
		{
			frame.CascadeViewProjection[index] = cascades[static_cast<std::size_t>(index)].ViewProjection;
			frame.CascadeSplits[index] = cascades[static_cast<std::size_t>(index)].SplitFar;
			frame.CascadeTexelSizes[index] = cascades[static_cast<std::size_t>(index)].TexelWorldSize;
		}
		frame.ShadowParams = Vector4(1.0f / static_cast<float>(shadowResolution), scene.Shadows.DepthBias,
									 scene.Shadows.NormalBias, scene.Shadows.Softness);
		frame.EnvironmentParams =
			Vector4(scene.Environment.Intensity, static_cast<float>(EnvironmentBaker::PrefilteredMipCount),
					scene.Environment.Rotation, scene.Environment.ShowSky ? 1.0f : 0.0f);
		frame.BackgroundColor = Vector4(scene.Environment.BackgroundColor, 1.0f);
		frame.SsaoParams = Vector4(scene.Post.AmbientOcclusionRadius, scene.Post.AmbientOcclusionIntensity, 0.02f,
								   scene.Post.AmbientOcclusion ? 1.0f : 0.0f);
		const int lightCount = std::min(static_cast<int>(scene.Lights.size()), kMaxLights);
		frame.LightInfo = Vector4(static_cast<float>(lightCount), 0.0f, 0.0f, 0.0f);
		for (int index = 0; index < lightCount; ++index)
		{
			const RenderLight& light = scene.Lights[static_cast<std::size_t>(index)];
			const bool spot = light.Type == RenderLightType::Spot;
			const Vector3 direction =
				glm::length(light.Direction) > 1.0e-6f ? glm::normalize(light.Direction) : Vector3(0.0f, -1.0f, 0.0f);
			frame.Lights[index * 4 + 0] = Vector4(light.Position, std::max(light.Range, 0.01f));
			frame.Lights[index * 4 + 1] = Vector4(light.Color, light.Intensity);
			frame.Lights[index * 4 + 2] = Vector4(direction, spot ? 1.0f : 0.0f);
			frame.Lights[index * 4 + 3] =
				Vector4(std::cos(std::min(light.InnerAngle, light.OuterAngle)), std::cos(light.OuterAngle), 0.0f, 0.0f);
		}
		Commands->writeBuffer(FrameBuffer, &frame, sizeof(frame));

		BuildDrawLists(scene, Frustum::FromMatrix(camera.Projection * camera.View));

		nvrhi::BindingSetDesc frameDesc;
		frameDesc.addItem(nvrhi::BindingSetItem::ConstantBuffer(0, FrameBuffer))
			.addItem(nvrhi::BindingSetItem::PushConstants(1, sizeof(DrawConstants)));
		nvrhi::BindingSetHandle frameSet = Device->createBindingSet(frameDesc, FrameLayout);

		// Shadow cascades.
		Commands->clearDepthStencilTexture(ShadowMap, nvrhi::AllSubresources, true, 1.0f, false, 0);
		if (sunShadows)
		{
			for (int cascade = 0; cascade < ShadowSettings::CascadeCount; ++cascade)
			{
				const Frustum cascadeFrustum =
					Frustum::FromMatrix(cascades[static_cast<std::size_t>(cascade)].ViewProjection);
				for (const DrawCommand& caster : Casters)
				{
					if (!cascadeFrustum.Intersects(caster.WorldBounds, true))
						continue;
					DrawConstants constants = caster.Constants;
					constants.MaterialFlags.w = static_cast<float>(cascade);
					Draw(caster, ShadowPipeline, ShadowFramebuffers[static_cast<std::size_t>(cascade)], frameSet,
						 nullptr, shadowResolution, shadowResolution, constants);
				}
			}
		}

		// Depth and view-space normals.
		Commands->clearDepthStencilTexture(Depth, nvrhi::AllSubresources, true, 1.0f, false, 0);
		Commands->clearTextureFloat(Normals, nvrhi::AllSubresources, nvrhi::Color(0.0f, 0.0f, 1.0f, 0.0f));
		for (const DrawCommand& command : Opaque)
			Draw(command, PrepassPipeline[command.DoubleSided ? 1 : 0], PrepassFramebuffer, frameSet, nullptr, width,
				 height, command.Constants);

		// Ambient occlusion.
		if (scene.Post.AmbientOcclusion)
		{
			nvrhi::BindingSetDesc ssaoDesc;
			ssaoDesc.addItem(nvrhi::BindingSetItem::Texture_SRV(0, Depth))
				.addItem(nvrhi::BindingSetItem::Texture_SRV(1, Normals))
				.addItem(nvrhi::BindingSetItem::Sampler(0, PointClamp));
			DrawConstants constants;
			Fullscreen(SsaoPipeline, SsaoFramebuffer, {frameSet, Device->createBindingSet(ssaoDesc, TwoTextureLayout)},
					   &constants, sizeof(constants), width, height);

			const auto blur = [&](nvrhi::ITexture* source, nvrhi::IFramebuffer* target, Vector2 step)
			{
				nvrhi::BindingSetDesc desc;
				desc.addItem(nvrhi::BindingSetItem::Texture_SRV(0, source))
					.addItem(nvrhi::BindingSetItem::Texture_SRV(1, Depth))
					.addItem(nvrhi::BindingSetItem::Sampler(0, PointClamp));
				DrawConstants blurConstants;
				blurConstants.BaseColor = Vector4(step, 0.0f, 0.0f);
				Fullscreen(BlurPipeline, target, {frameSet, Device->createBindingSet(desc, TwoTextureLayout)},
						   &blurConstants, sizeof(blurConstants), width, height);
			};
			blur(Ssao, SsaoTempFramebuffer, Vector2(1.0f / static_cast<float>(width), 0.0f));
			blur(SsaoTemp, SsaoFramebuffer, Vector2(0.0f, 1.0f / static_cast<float>(height)));
		}
		else
			Commands->clearTextureFloat(Ssao, nvrhi::AllSubresources, nvrhi::Color(1.0f));

		// Forward shading.
		nvrhi::BindingSetDesc lightingDesc;
		lightingDesc.addItem(nvrhi::BindingSetItem::Texture_SRV(0, Ssao))
			.addItem(nvrhi::BindingSetItem::Texture_SRV(1, ShadowMap, nvrhi::Format::UNKNOWN, nvrhi::AllSubresources,
														nvrhi::TextureDimension::Texture2DArray))
			.addItem(nvrhi::BindingSetItem::Texture_SRV(2, Environment.GetIrradiance(), nvrhi::Format::UNKNOWN,
														nvrhi::AllSubresources, nvrhi::TextureDimension::TextureCube))
			.addItem(nvrhi::BindingSetItem::Texture_SRV(3, Environment.GetPrefiltered(), nvrhi::Format::UNKNOWN,
														nvrhi::AllSubresources, nvrhi::TextureDimension::TextureCube))
			.addItem(nvrhi::BindingSetItem::Texture_SRV(4, Environment.GetBrdfLut()))
			.addItem(nvrhi::BindingSetItem::Sampler(0, LinearClamp))
			.addItem(nvrhi::BindingSetItem::Sampler(1, ShadowCompare));
		nvrhi::BindingSetHandle lightingSet = Device->createBindingSet(lightingDesc, LightingLayout);

		Commands->clearTextureFloat(Hdr, nvrhi::AllSubresources, nvrhi::Color(0.0f));
		for (const DrawCommand& command : Opaque)
			Draw(command, OpaquePipeline[command.DoubleSided ? 1 : 0], HdrFramebuffer, frameSet, lightingSet, width,
				 height, command.Constants);

		{
			nvrhi::BindingSetDesc skyDesc;
			skyDesc
				.addItem(nvrhi::BindingSetItem::Texture_SRV(0, Environment.GetEnvironment(), nvrhi::Format::UNKNOWN,
															nvrhi::AllSubresources,
															nvrhi::TextureDimension::TextureCube))
				.addItem(nvrhi::BindingSetItem::Sampler(0, LinearClamp));
			DrawConstants constants;
			constants.BaseColor =
				Vector4(Environment.IsProcedural() ? 1.0f : 0.0f, scene.Environment.Intensity, 0.0f, 0.0f);
			Fullscreen(SkyPipeline, HdrFramebuffer, {frameSet, Device->createBindingSet(skyDesc, OneTextureLayout)},
					   &constants, sizeof(constants), width, height);
		}

		for (const DrawCommand& command : Transparent)
			Draw(command, BlendPipeline[command.DoubleSided ? 1 : 0], HdrFramebuffer, frameSet, lightingSet, width,
				 height, command.Constants);

		// Bloom.
		const auto bloomSet = [&](nvrhi::ITexture* source, std::uint32_t mip)
		{
			nvrhi::BindingSetDesc desc;
			desc.addItem(nvrhi::BindingSetItem::Texture_SRV(0, source, nvrhi::Format::UNKNOWN,
															nvrhi::TextureSubresourceSet(mip, 1, 0, 1)))
				.addItem(nvrhi::BindingSetItem::Sampler(0, LinearClamp))
				.addItem(nvrhi::BindingSetItem::PushConstants(0, sizeof(Vec4Constants)));
			return Device->createBindingSet(desc, BloomLayout);
		};
		const auto mipSize = [&](std::uint32_t mip)
		{
			const nvrhi::TextureDesc& desc = Bloom->getDesc();
			return std::make_pair(std::max(desc.width >> mip, 1u), std::max(desc.height >> mip, 1u));
		};
		if (scene.Post.Bloom && scene.Post.BloomStrength > 0.0f)
		{
			Vec4Constants down;
			down.Params = Vector4(1.0f / static_cast<float>(width), 1.0f / static_cast<float>(height), 1.0f, 0.0f);
			auto [firstWidth, firstHeight] = mipSize(0);
			Fullscreen(BloomDownPipeline, BloomFramebuffers[0], {bloomSet(Hdr, 0)}, &down, sizeof(down), firstWidth,
					   firstHeight);
			for (std::uint32_t mip = 1; mip < BloomMips; ++mip)
			{
				auto [sourceWidth, sourceHeight] = mipSize(mip - 1);
				auto [targetWidth, targetHeight] = mipSize(mip);
				down.Params = Vector4(1.0f / static_cast<float>(sourceWidth), 1.0f / static_cast<float>(sourceHeight),
									  0.0f, 0.0f);
				Fullscreen(BloomDownPipeline, BloomFramebuffers[mip], {bloomSet(Bloom, mip - 1)}, &down, sizeof(down),
						   targetWidth, targetHeight);
			}
			for (std::uint32_t mip = BloomMips - 1; mip > 0; --mip)
			{
				auto [sourceWidth, sourceHeight] = mipSize(mip);
				auto [targetWidth, targetHeight] = mipSize(mip - 1);
				Vec4Constants up;
				up.Params = Vector4(1.0f / static_cast<float>(sourceWidth), 1.0f / static_cast<float>(sourceHeight),
									1.0f, 0.0f);
				Fullscreen(BloomUpPipeline, BloomFramebuffers[mip - 1], {bloomSet(Bloom, mip)}, &up, sizeof(up),
						   targetWidth, targetHeight);
			}
		}
		else
			Commands->clearTextureFloat(Bloom, nvrhi::AllSubresources, nvrhi::Color(0.0f));

		// Tonemap and anti-aliasing.
		{
			nvrhi::BindingSetDesc desc;
			desc.addItem(nvrhi::BindingSetItem::Texture_SRV(0, Hdr))
				.addItem(nvrhi::BindingSetItem::Texture_SRV(1, Bloom, nvrhi::Format::UNKNOWN,
															nvrhi::TextureSubresourceSet(0, 1, 0, 1)))
				.addItem(nvrhi::BindingSetItem::Sampler(0, LinearClamp))
				.addItem(nvrhi::BindingSetItem::PushConstants(0, sizeof(Vec4Constants)));
			Vec4Constants constants;
			constants.Params = Vector4(scene.Post.Exposure, scene.Post.Bloom ? scene.Post.BloomStrength : 0.0f,
									   static_cast<float>(scene.Post.Tonemap), scene.Post.Vignette);
			Fullscreen(TonemapPipeline, LdrFramebuffer, {Device->createBindingSet(desc, TonemapLayout)}, &constants,
					   sizeof(constants), width, height);

			Vec4Constants fxaa;
			fxaa.Params = Vector4(1.0f / static_cast<float>(width), 1.0f / static_cast<float>(height),
								  scene.Post.AntiAliasing ? 1.0f : 0.0f, 0.0f);
			Fullscreen(FxaaPipeline, OutputFramebuffer, {bloomSet(Ldr, 0)}, &fxaa, sizeof(fxaa), width, height);
		}

		// Editor overlays.
		if (scene.ShowGrid)
		{
			nvrhi::BindingSetDesc desc;
			desc.addItem(nvrhi::BindingSetItem::Texture_SRV(0, Depth))
				.addItem(nvrhi::BindingSetItem::Sampler(0, PointClamp));
			DrawConstants constants;
			Fullscreen(GridPipeline, OutputFramebuffer, {frameSet, Device->createBindingSet(desc, OneTextureLayout)},
					   &constants, sizeof(constants), width, height);
		}

		const bool anySelected =
			std::any_of(Opaque.begin(), Opaque.end(), [](const DrawCommand& command) { return command.Selected; }) ||
			std::any_of(Transparent.begin(), Transparent.end(),
						[](const DrawCommand& command) { return command.Selected; });
		if (anySelected)
		{
			Commands->clearTextureFloat(Mask, nvrhi::AllSubresources, nvrhi::Color(0.0f));
			for (const std::vector<DrawCommand>* list : {&Opaque, &Transparent})
			{
				for (const DrawCommand& command : *list)
				{
					if (command.Selected)
						Draw(command, MaskPipeline, MaskFramebuffer, frameSet, nullptr, width, height,
							 command.Constants);
				}
			}

			nvrhi::BindingSetDesc desc;
			desc.addItem(nvrhi::BindingSetItem::Texture_SRV(0, Mask))
				.addItem(nvrhi::BindingSetItem::Sampler(0, PointClamp))
				.addItem(nvrhi::BindingSetItem::PushConstants(0, sizeof(OutlineConstants)));
			OutlineConstants constants;
			constants.TexelAndWidth =
				Vector4(1.0f / static_cast<float>(width), 1.0f / static_cast<float>(height), 2.0f, 0.0f);
			constants.Color = Vector4(1.0f, 0.62f, 0.15f, 1.0f);
			Fullscreen(OutlinePipeline, OutputFramebuffer, {Device->createBindingSet(desc, OutlineLayout)}, &constants,
					   sizeof(constants), width, height);
		}

		Commands->close();
		Device->executeCommandList(Commands);
	}

	SceneRenderer::SceneRenderer(nvrhi::IDevice* device) : m_Impl(std::make_unique<Impl>())
	{
		m_Impl->Device = device;
	}

	SceneRenderer::~SceneRenderer()
	{
		if (m_Impl->Device)
			m_Impl->Device->waitForIdle();
	}

	bool SceneRenderer::Initialize(std::string& error)
	{
		return m_Impl->Initialize(error);
	}

	void SceneRenderer::Render(const RenderScene& scene, std::uint32_t width, std::uint32_t height)
	{
		m_Impl->Render(scene, width, height);
	}

	nvrhi::ITexture* SceneRenderer::GetOutput() const
	{
		return m_Impl->Output;
	}

	std::uint32_t SceneRenderer::GetWidth() const
	{
		return m_Impl->Width;
	}

	std::uint32_t SceneRenderer::GetHeight() const
	{
		return m_Impl->Height;
	}

	const RenderStats& SceneRenderer::GetStats() const
	{
		return m_Impl->Stats;
	}

	bool SceneRenderer::ReadOutput(Image& image, std::string& error)
	{
		return ReadTextureRgba8(m_Impl->Device, m_Impl->Output, image, error);
	}

	void SceneRenderer::ClearAssetCache()
	{
		m_Impl->Device->waitForIdle();
		m_Impl->Meshes.clear();
		m_Impl->OverrideTextures.clear();
	}

} // namespace Tension
