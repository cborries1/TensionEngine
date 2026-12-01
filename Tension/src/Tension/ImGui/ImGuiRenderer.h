#pragma once

#include <nvrhi/nvrhi.h>

#include <imgui.h>

#include <unordered_map>
#include <vector>

namespace Tension
{

	// Dear ImGui renderer backend on NVRHI. ImTextureID values are nvrhi::ITexture pointers, so any
	// texture with shader-resource usage can be shown with ImGui::Image. The backend creates and
	// updates the font atlas textures that Dear ImGui requests (ImGuiBackendFlags_RendererHasTextures).
	class ImGuiRenderer
	{
	public:
		explicit ImGuiRenderer(nvrhi::IDevice* device);
		~ImGuiRenderer();

		ImGuiRenderer(const ImGuiRenderer&) = delete;
		ImGuiRenderer& operator=(const ImGuiRenderer&) = delete;

		// Registers the backend with the current ImGui context.
		bool Initialize(std::string& error);
		void Shutdown();

		// Records draw data into framebuffer. The framebuffer's first color attachment is the target.
		void Render(ImDrawData* drawData, nvrhi::IFramebuffer* framebuffer);

		static ImTextureID ToTextureId(nvrhi::ITexture* texture)
		{
			return static_cast<ImTextureID>(reinterpret_cast<std::uintptr_t>(texture));
		}

	private:
		void UpdateTexture(nvrhi::ICommandList* commands, ImTextureData* texture);
		nvrhi::IGraphicsPipeline* PipelineFor(nvrhi::IFramebuffer* framebuffer);
		nvrhi::IBindingSet* BindingFor(nvrhi::ITexture* texture);

		nvrhi::DeviceHandle m_Device;
		nvrhi::CommandListHandle m_Commands;
		nvrhi::ShaderHandle m_VertexShader;
		nvrhi::ShaderHandle m_PixelShader;
		nvrhi::InputLayoutHandle m_InputLayout;
		nvrhi::BindingLayoutHandle m_BindingLayout;
		nvrhi::SamplerHandle m_Sampler;
		nvrhi::BufferHandle m_VertexBuffer;
		nvrhi::BufferHandle m_IndexBuffer;
		std::unordered_map<nvrhi::Format, nvrhi::GraphicsPipelineHandle> m_Pipelines;
		std::unordered_map<nvrhi::ITexture*, nvrhi::BindingSetHandle> m_Bindings;
		std::vector<ImDrawVert> m_Vertices;
		std::vector<ImDrawIdx> m_Indices;
		bool m_Initialized = false;
	};

} // namespace Tension
