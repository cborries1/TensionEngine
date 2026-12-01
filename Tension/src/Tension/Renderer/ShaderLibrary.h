#pragma once

#include <nvrhi/nvrhi.h>

#include <cstddef>

// SPIR-V compiled from Tension/shaders at build time. See cmake/TensionEmbed.cmake.
#define TN_EMBEDDED_SHADERS(X)                                                                                         \
	X(mesh_vert)                                                                                                       \
	X(shadow_vert)                                                                                                     \
	X(shadow_frag)                                                                                                     \
	X(prepass_frag)                                                                                                    \
	X(forward_frag)                                                                                                    \
	X(mask_frag)                                                                                                       \
	X(fullscreen_vert)                                                                                                 \
	X(ssao_frag)                                                                                                       \
	X(blur_frag)                                                                                                       \
	X(sky_vert)                                                                                                        \
	X(sky_frag)                                                                                                        \
	X(bloom_down_frag)                                                                                                 \
	X(bloom_up_frag)                                                                                                   \
	X(tonemap_frag)                                                                                                    \
	X(fxaa_frag)                                                                                                       \
	X(grid_frag)                                                                                                       \
	X(outline_frag)                                                                                                    \
	X(imgui_vert)                                                                                                      \
	X(imgui_frag)                                                                                                      \
	X(sky_comp)                                                                                                        \
	X(equirect_comp)                                                                                                   \
	X(downsample_comp)                                                                                                 \
	X(irradiance_comp)                                                                                                 \
	X(prefilter_comp)                                                                                                  \
	X(brdf_comp)

namespace Tension::Embedded
{
#define TN_DECLARE_SHADER(name)                                                                                        \
	extern const unsigned char Shader_##name[];                                                                        \
	extern const std::size_t Shader_##name##Size;
	TN_EMBEDDED_SHADERS(TN_DECLARE_SHADER)
#undef TN_DECLARE_SHADER
} // namespace Tension::Embedded

// Creates an NVRHI shader from embedded SPIR-V, for example TN_CREATE_SHADER(device, Vertex, mesh_vert).
#define TN_CREATE_SHADER(device, stage, name)                                                                          \
	(device)->createShader(                                                                                            \
		nvrhi::ShaderDesc().setShaderType(nvrhi::ShaderType::stage).setEntryName("main").setDebugName(#name),          \
		::Tension::Embedded::Shader_##name, ::Tension::Embedded::Shader_##name##Size)
