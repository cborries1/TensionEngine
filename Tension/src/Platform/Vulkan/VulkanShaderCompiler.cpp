#include "Platform/Vulkan/VulkanShaders.h"

#include "Platform/Vulkan/VulkanPbrShaders.h"

#include <glslang/Public/ResourceLimits.h>
#include <glslang/Public/ShaderLang.h>
#include <SPIRV/GlslangToSpv.h>

namespace Tension
{

	namespace
	{

		bool s_GlslangInitialized = false;

		void EnsureGlslang()
		{
			if (s_GlslangInitialized)
				return;

			glslang::InitializeProcess();
			s_GlslangInitialized = true;
		}

		SpirvBinary CompileStage(EShLanguage stage, const char* source, const char* name)
		{
			EnsureGlslang();

			SpirvBinary binary;
			glslang::TShader shader(stage);
			shader.setStrings(&source, 1);
			shader.setEnvInput(glslang::EShSourceGlsl, stage, glslang::EShClientVulkan, 100);
			shader.setEnvClient(glslang::EShClientVulkan, glslang::EShTargetVulkan_1_2);
			shader.setEnvTarget(glslang::EShTargetSpv, glslang::EShTargetSpv_1_5);

			const EShMessages messages = static_cast<EShMessages>(EShMsgSpvRules | EShMsgVulkanRules);
			if (!shader.parse(GetDefaultResources(), 450, false, messages))
			{
				binary.Error = std::string(name) + ": " + shader.getInfoLog();
				return binary;
			}

			glslang::TProgram program;
			program.addShader(&shader);
			if (!program.link(messages) || program.getIntermediate(stage) == nullptr)
			{
				binary.Error = std::string(name) + ": " + program.getInfoLog();
				return binary;
			}

			glslang::GlslangToSpv(*program.getIntermediate(stage), binary.Words);
			if (binary.Words.empty())
				binary.Error = std::string(name) + ": SPIR-V generation produced no words";

			return binary;
		}

	} // namespace

	std::string PbrShaderBinaries::FirstError() const
	{
		const SpirvBinary* binaries[] = {&DepthVertex,		&DepthFragment, &GeometryVertex, &GeometryFragment,
										 &FullscreenVertex, &SsaoFragment,	&BlurFragment,	 &TonemapFragment};
		for (const SpirvBinary* binary : binaries)
		{
			if (!binary->Error.empty())
				return binary->Error;
		}

		return {};
	}

	PbrShaderBinaries CompilePbrShaderBinaries()
	{
		PbrShaderBinaries binaries;
		binaries.DepthVertex = CompileStage(EShLangVertex, kDepthVertexShader, "DepthVertex");
		binaries.DepthFragment = CompileStage(EShLangFragment, kDepthFragmentShader, "DepthFragment");
		binaries.GeometryVertex = CompileStage(EShLangVertex, kGeometryVertexShader, "GeometryVertex");
		binaries.GeometryFragment = CompileStage(EShLangFragment, kGeometryFragmentShader, "GeometryFragment");
		binaries.FullscreenVertex = CompileStage(EShLangVertex, kFullscreenVertexShader, "FullscreenVertex");
		binaries.SsaoFragment = CompileStage(EShLangFragment, kSsaoFragmentShader, "SsaoFragment");
		binaries.BlurFragment = CompileStage(EShLangFragment, kBlurFragmentShader, "BlurFragment");
		binaries.TonemapFragment = CompileStage(EShLangFragment, kTonemapFragmentShader, "TonemapFragment");
		return binaries;
	}

} // namespace Tension
