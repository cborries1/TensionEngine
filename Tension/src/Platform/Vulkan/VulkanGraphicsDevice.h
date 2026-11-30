#pragma once

#include "Tension/Platform/GraphicsDevice.h"

#include "Platform/Vulkan/VulkanShaders.h"

#include <nvrhi/vulkan.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace Tension
{

	struct VulkanPbrResources
	{
		nvrhi::TextureHandle Direct;
		nvrhi::TextureHandle Indirect;
		nvrhi::TextureHandle Normal;
		nvrhi::TextureHandle Depth;
		nvrhi::TextureHandle Shadow;
		nvrhi::TextureHandle Ssao;
		nvrhi::TextureHandle SsaoBlur;
		nvrhi::TextureHandle Present;
		nvrhi::TextureHandle White;
		nvrhi::TextureHandle FlatNormal;
		nvrhi::BufferHandle Frame;
		nvrhi::SamplerHandle LinearWrap;
		nvrhi::SamplerHandle LinearClamp;
		nvrhi::SamplerHandle NearestClamp;
		nvrhi::InputLayoutHandle Input;
		nvrhi::ShaderHandle DepthVertex;
		nvrhi::ShaderHandle DepthFragment;
		nvrhi::ShaderHandle GeometryVertex;
		nvrhi::ShaderHandle GeometryFragment;
		nvrhi::ShaderHandle FullscreenVertex;
		nvrhi::ShaderHandle SsaoFragment;
		nvrhi::ShaderHandle BlurFragment;
		nvrhi::ShaderHandle TonemapFragment;
		nvrhi::BindingLayoutHandle DepthLayout;
		nvrhi::BindingLayoutHandle FrameLayout;
		nvrhi::BindingLayoutHandle SsaoFrameLayout;
		nvrhi::BindingLayoutHandle MaterialLayout;
		nvrhi::BindingLayoutHandle SsaoLayout;
		nvrhi::BindingLayoutHandle BlurLayout;
		nvrhi::BindingLayoutHandle TonemapLayout;
		nvrhi::GraphicsPipelineHandle DepthPipeline;
		nvrhi::GraphicsPipelineHandle DepthDoubleSided;
		nvrhi::GraphicsPipelineHandle GeometryPipeline;
		nvrhi::GraphicsPipelineHandle GeometryDoubleSided;
		nvrhi::GraphicsPipelineHandle BlendPipeline;
		nvrhi::GraphicsPipelineHandle BlendDoubleSided;
		nvrhi::GraphicsPipelineHandle SsaoPipeline;
		nvrhi::GraphicsPipelineHandle BlurPipeline;
		nvrhi::GraphicsPipelineHandle TonemapPipeline;
		nvrhi::FramebufferHandle ShadowFramebuffer;
		nvrhi::FramebufferHandle GeometryFramebuffer;
		nvrhi::FramebufferHandle SsaoFramebuffer;
		nvrhi::FramebufferHandle BlurFramebuffer;
		nvrhi::FramebufferHandle PresentFramebuffer;
		nvrhi::StagingTextureHandle PresentReadback;
		std::uint32_t Width = 0;
		std::uint32_t Height = 0;
		std::uint32_t ShadowResolution = 0;
	};

	// Records NVRHI messages. A null callback is a null call inside NVRHI, so the device always has one.
	class DeviceMessages final : public nvrhi::IMessageCallback
	{
	public:
		void message(nvrhi::MessageSeverity severity, const char* messageText) override;
		void Clear();
		bool HasError() const
		{
			return m_Error;
		}
		const std::string& Text() const
		{
			return m_Text;
		}

	private:
		bool m_Error = false;
		std::string m_Text;
	};

	class VulkanGraphicsDevice : public GraphicsDevice
	{
	public:
		~VulkanGraphicsDevice() override;

		GraphicsApi GetApi() const override;
		bool IsAcquired() const override;
		bool TryAcquire() override;
		std::string_view AcquireError() const override;
		bool CompilePbrShaders(std::string& error) override;
		GpuSubmitStatus ExecutePbrFrame(const RenderWorld& world, const PreparedFrame& frame,
										std::string& error) override;
		bool ReadPresentedImage(std::uint8_t* rgba, std::uint32_t width, std::uint32_t height,
								std::string& error) override;

		nvrhi::DeviceHandle GetDevice() const
		{
			return m_Device;
		}
		const PbrShaderBinaries& Shaders() const
		{
			return m_Shaders;
		}

	private:
		VkInstance m_Instance = VK_NULL_HANDLE;
		VkDevice m_VulkanDevice = VK_NULL_HANDLE;
		nvrhi::vulkan::DeviceHandle m_Device;
		std::string m_AcquireError;
		std::string m_ReadbackError;
		PbrShaderBinaries m_Shaders;
		bool m_ShadersCompiled = false;
		std::unique_ptr<VulkanPbrResources> m_Pbr;
		DeviceMessages m_Messages;
		std::vector<std::uint8_t> m_Presented;
		std::uint32_t m_PresentedWidth = 0;
		std::uint32_t m_PresentedHeight = 0;
	};

} // namespace Tension
