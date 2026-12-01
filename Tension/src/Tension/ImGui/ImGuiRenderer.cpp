#include "Tension/ImGui/ImGuiRenderer.h"

#include "Tension/Renderer/ShaderLibrary.h"

#include <cstddef>
#include <string>

namespace Tension
{

	namespace
	{

		struct ImGuiConstants
		{
			float ScaleTranslate[4];
		};

		// Owned by ImTextureData::BackendUserData for textures the backend created.
		struct BackendTexture
		{
			nvrhi::TextureHandle Texture;
		};

	} // namespace

	ImGuiRenderer::ImGuiRenderer(nvrhi::IDevice* device) : m_Device(device) {}

	ImGuiRenderer::~ImGuiRenderer()
	{
		Shutdown();
	}

	bool ImGuiRenderer::Initialize(std::string& error)
	{
		ImGuiIO& io = ImGui::GetIO();
		io.BackendRendererName = "Tension NVRHI";
		io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset | ImGuiBackendFlags_RendererHasTextures;

		ImGuiPlatformIO& platform = ImGui::GetPlatformIO();
		platform.Renderer_TextureMaxWidth = 8192;
		platform.Renderer_TextureMaxHeight = 8192;

		m_Commands = m_Device->createCommandList();
		m_VertexShader = TN_CREATE_SHADER(m_Device, Vertex, imgui_vert);
		m_PixelShader = TN_CREATE_SHADER(m_Device, Pixel, imgui_frag);
		if (!m_VertexShader || !m_PixelShader)
		{
			error = "ImGui shaders failed to load";
			return false;
		}

		const nvrhi::VertexAttributeDesc attributes[] = {
			nvrhi::VertexAttributeDesc()
				.setName("POSITION")
				.setFormat(nvrhi::Format::RG32_FLOAT)
				.setOffset(offsetof(ImDrawVert, pos))
				.setElementStride(sizeof(ImDrawVert)),
			nvrhi::VertexAttributeDesc()
				.setName("TEXCOORD")
				.setFormat(nvrhi::Format::RG32_FLOAT)
				.setOffset(offsetof(ImDrawVert, uv))
				.setElementStride(sizeof(ImDrawVert)),
			nvrhi::VertexAttributeDesc()
				.setName("COLOR")
				.setFormat(nvrhi::Format::RGBA8_UNORM)
				.setOffset(offsetof(ImDrawVert, col))
				.setElementStride(sizeof(ImDrawVert)),
		};
		m_InputLayout = m_Device->createInputLayout(attributes, 3);

		nvrhi::BindingLayoutDesc layout;
		layout.setVisibility(nvrhi::ShaderType::All)
			.addItem(nvrhi::BindingLayoutItem::Texture_SRV(0))
			.addItem(nvrhi::BindingLayoutItem::Sampler(0))
			.addItem(nvrhi::BindingLayoutItem::PushConstants(0, sizeof(ImGuiConstants)));
		m_BindingLayout = m_Device->createBindingLayout(layout);

		nvrhi::SamplerDesc sampler;
		sampler.setAllFilters(true).setAllAddressModes(nvrhi::SamplerAddressMode::Wrap);
		m_Sampler = m_Device->createSampler(sampler);

		m_Initialized = true;
		return true;
	}

	void ImGuiRenderer::Shutdown()
	{
		if (!m_Initialized)
			return;

		if (ImGui::GetCurrentContext() != nullptr)
		{
			for (ImTextureData* texture : ImGui::GetPlatformIO().Textures)
			{
				if (texture->RefCount != 1)
					continue;
				delete static_cast<BackendTexture*>(texture->BackendUserData);
				texture->BackendUserData = nullptr;
				texture->SetTexID(ImTextureID_Invalid);
				texture->SetStatus(ImTextureStatus_Destroyed);
			}
			ImGuiIO& io = ImGui::GetIO();
			io.BackendRendererName = nullptr;
			io.BackendFlags &= ~(ImGuiBackendFlags_RendererHasVtxOffset | ImGuiBackendFlags_RendererHasTextures);
		}

		m_Device->waitForIdle();
		m_Bindings.clear();
		m_Pipelines.clear();
		m_Initialized = false;
	}

	void ImGuiRenderer::UpdateTexture(nvrhi::ICommandList* commands, ImTextureData* texture)
	{
		if (texture->Status == ImTextureStatus_WantCreate)
		{
			nvrhi::TextureDesc desc;
			desc.setWidth(static_cast<std::uint32_t>(texture->Width))
				.setHeight(static_cast<std::uint32_t>(texture->Height))
				.setFormat(nvrhi::Format::RGBA8_UNORM)
				.setDebugName("ImGuiTexture")
				.setInitialState(nvrhi::ResourceStates::ShaderResource)
				.setKeepInitialState(true);
			auto* backend = new BackendTexture{m_Device->createTexture(desc)};
			commands->writeTexture(backend->Texture, 0, 0, texture->GetPixels(),
								   static_cast<std::size_t>(texture->GetPitch()));
			texture->BackendUserData = backend;
			texture->SetTexID(ToTextureId(backend->Texture));
			texture->SetStatus(ImTextureStatus_OK);
			return;
		}

		if (texture->Status == ImTextureStatus_WantUpdates)
		{
			// Glyphs are added rarely, and the atlas is small, so the whole image is uploaded.
			auto* backend = static_cast<BackendTexture*>(texture->BackendUserData);
			commands->writeTexture(backend->Texture, 0, 0, texture->GetPixels(),
								   static_cast<std::size_t>(texture->GetPitch()));
			texture->SetStatus(ImTextureStatus_OK);
			return;
		}

		if (texture->Status == ImTextureStatus_WantDestroy && texture->UnusedFrames > 0)
		{
			delete static_cast<BackendTexture*>(texture->BackendUserData);
			texture->BackendUserData = nullptr;
			texture->SetTexID(ImTextureID_Invalid);
			texture->SetStatus(ImTextureStatus_Destroyed);
		}
	}

	nvrhi::IGraphicsPipeline* ImGuiRenderer::PipelineFor(nvrhi::IFramebuffer* framebuffer)
	{
		const nvrhi::FramebufferInfoEx& info = framebuffer->getFramebufferInfo();
		const nvrhi::Format format = info.colorFormats.empty() ? nvrhi::Format::UNKNOWN : info.colorFormats[0];
		auto found = m_Pipelines.find(format);
		if (found != m_Pipelines.end())
			return found->second;

		nvrhi::GraphicsPipelineDesc desc;
		desc.setPrimType(nvrhi::PrimitiveType::TriangleList)
			.setInputLayout(m_InputLayout)
			.setVertexShader(m_VertexShader)
			.setPixelShader(m_PixelShader)
			.addBindingLayout(m_BindingLayout);
		desc.renderState.rasterState.setCullNone().enableScissor();
		desc.renderState.depthStencilState.disableDepthTest().disableDepthWrite();
		desc.renderState.blendState.targets[0]
			.enableBlend()
			.setSrcBlend(nvrhi::BlendFactor::SrcAlpha)
			.setDestBlend(nvrhi::BlendFactor::InvSrcAlpha)
			.setSrcBlendAlpha(nvrhi::BlendFactor::One)
			.setDestBlendAlpha(nvrhi::BlendFactor::InvSrcAlpha);

		nvrhi::GraphicsPipelineHandle pipeline = m_Device->createGraphicsPipeline(desc, info);
		m_Pipelines[format] = pipeline;
		return pipeline;
	}

	nvrhi::IBindingSet* ImGuiRenderer::BindingFor(nvrhi::ITexture* texture)
	{
		auto found = m_Bindings.find(texture);
		if (found != m_Bindings.end())
			return found->second;

		nvrhi::BindingSetDesc desc;
		desc.addItem(nvrhi::BindingSetItem::Texture_SRV(0, texture))
			.addItem(nvrhi::BindingSetItem::Sampler(0, m_Sampler))
			.addItem(nvrhi::BindingSetItem::PushConstants(0, sizeof(ImGuiConstants)));
		nvrhi::BindingSetHandle binding = m_Device->createBindingSet(desc, m_BindingLayout);
		m_Bindings[texture] = binding;
		return binding;
	}

	void ImGuiRenderer::Render(ImDrawData* drawData, nvrhi::IFramebuffer* framebuffer)
	{
		if (!m_Initialized || drawData == nullptr || framebuffer == nullptr)
			return;

		// Bindings hold references to their textures. Rebuilding them each frame lets textures that
		// are no longer shown (an old viewport size, a closed image) be released.
		m_Bindings.clear();

		m_Commands->open();
		if (drawData->Textures != nullptr)
		{
			for (ImTextureData* texture : *drawData->Textures)
			{
				if (texture->Status != ImTextureStatus_OK)
					UpdateTexture(m_Commands, texture);
			}
		}

		const float width = drawData->DisplaySize.x * drawData->FramebufferScale.x;
		const float height = drawData->DisplaySize.y * drawData->FramebufferScale.y;
		if (width <= 0.0f || height <= 0.0f || drawData->TotalVtxCount == 0)
		{
			m_Commands->close();
			m_Device->executeCommandList(m_Commands);
			return;
		}

		const std::size_t vertexBytes = static_cast<std::size_t>(drawData->TotalVtxCount) * sizeof(ImDrawVert);
		const std::size_t indexBytes = static_cast<std::size_t>(drawData->TotalIdxCount) * sizeof(ImDrawIdx);
		if (!m_VertexBuffer || m_VertexBuffer->getDesc().byteSize < vertexBytes)
		{
			nvrhi::BufferDesc desc;
			desc.setByteSize(vertexBytes + 5000 * sizeof(ImDrawVert))
				.setIsVertexBuffer(true)
				.setDebugName("ImGuiVertices")
				.setInitialState(nvrhi::ResourceStates::VertexBuffer)
				.setKeepInitialState(true);
			m_VertexBuffer = m_Device->createBuffer(desc);
		}
		if (!m_IndexBuffer || m_IndexBuffer->getDesc().byteSize < indexBytes)
		{
			nvrhi::BufferDesc desc;
			desc.setByteSize(indexBytes + 10000 * sizeof(ImDrawIdx))
				.setIsIndexBuffer(true)
				.setDebugName("ImGuiIndices")
				.setInitialState(nvrhi::ResourceStates::IndexBuffer)
				.setKeepInitialState(true);
			m_IndexBuffer = m_Device->createBuffer(desc);
		}

		m_Vertices.clear();
		m_Indices.clear();
		for (const ImDrawList* list : drawData->CmdLists)
		{
			m_Vertices.insert(m_Vertices.end(), list->VtxBuffer.begin(), list->VtxBuffer.end());
			m_Indices.insert(m_Indices.end(), list->IdxBuffer.begin(), list->IdxBuffer.end());
		}
		m_Commands->writeBuffer(m_VertexBuffer, m_Vertices.data(), vertexBytes);
		m_Commands->writeBuffer(m_IndexBuffer, m_Indices.data(), indexBytes);

		// Dear ImGui positions grow downward. NVRHI's Vulkan viewport puts clip-space +Y at the top.
		ImGuiConstants constants{};
		constants.ScaleTranslate[0] = 2.0f / drawData->DisplaySize.x;
		constants.ScaleTranslate[1] = -2.0f / drawData->DisplaySize.y;
		constants.ScaleTranslate[2] = -1.0f - drawData->DisplayPos.x * constants.ScaleTranslate[0];
		constants.ScaleTranslate[3] = 1.0f - drawData->DisplayPos.y * constants.ScaleTranslate[1];

		nvrhi::IGraphicsPipeline* pipeline = PipelineFor(framebuffer);
		const ImVec2 clipOffset = drawData->DisplayPos;
		const ImVec2 clipScale = drawData->FramebufferScale;

		std::uint32_t vertexOffset = 0;
		std::uint32_t indexOffset = 0;
		for (const ImDrawList* list : drawData->CmdLists)
		{
			for (const ImDrawCmd& command : list->CmdBuffer)
			{
				if (command.UserCallback != nullptr)
				{
					if (command.UserCallback != ImGui::GetPlatformIO().DrawCallback_ResetRenderState)
						command.UserCallback(list, &command);
					continue;
				}

				const float minX = (command.ClipRect.x - clipOffset.x) * clipScale.x;
				const float minY = (command.ClipRect.y - clipOffset.y) * clipScale.y;
				const float maxX = (command.ClipRect.z - clipOffset.x) * clipScale.x;
				const float maxY = (command.ClipRect.w - clipOffset.y) * clipScale.y;
				if (maxX <= minX || maxY <= minY || maxX <= 0.0f || maxY <= 0.0f || minX >= width || minY >= height)
					continue;

				auto* texture = reinterpret_cast<nvrhi::ITexture*>(static_cast<std::uintptr_t>(command.GetTexID()));
				if (texture == nullptr)
					continue;

				nvrhi::GraphicsState state;
				state.setPipeline(pipeline)
					.setFramebuffer(framebuffer)
					.addBindingSet(BindingFor(texture))
					.addVertexBuffer(nvrhi::VertexBufferBinding().setBuffer(m_VertexBuffer).setSlot(0))
					.setIndexBuffer(
						nvrhi::IndexBufferBinding()
							.setBuffer(m_IndexBuffer)
							.setFormat(sizeof(ImDrawIdx) == 2 ? nvrhi::Format::R16_UINT : nvrhi::Format::R32_UINT));
				state.viewport.addViewport(nvrhi::Viewport(width, height));
				state.viewport.addScissorRect(
					nvrhi::Rect(static_cast<int>(std::max(minX, 0.0f)), static_cast<int>(std::min(maxX, width)),
								static_cast<int>(std::max(minY, 0.0f)), static_cast<int>(std::min(maxY, height))));
				m_Commands->setGraphicsState(state);
				m_Commands->setPushConstants(&constants, sizeof(constants));

				nvrhi::DrawArguments arguments;
				arguments.setVertexCount(command.ElemCount)
					.setStartIndexLocation(indexOffset + command.IdxOffset)
					.setStartVertexLocation(vertexOffset + command.VtxOffset);
				m_Commands->drawIndexed(arguments);
			}
			vertexOffset += static_cast<std::uint32_t>(list->VtxBuffer.Size);
			indexOffset += static_cast<std::uint32_t>(list->IdxBuffer.Size);
		}

		m_Commands->close();
		m_Device->executeCommandList(m_Commands);
	}

} // namespace Tension
