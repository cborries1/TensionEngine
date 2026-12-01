// Shared declarations for the scene renderer.
// NVRHI binding offsets on Vulkan: textures 0, samplers 128, constant buffers 256, storage 384.

#ifndef TENSION_COMMON_GLSL
#define TENSION_COMMON_GLSL

#define MAX_LIGHTS 64
#define CASCADE_COUNT 4

const float kPi = 3.14159265359;

layout(set = 0, binding = 256, std140) uniform FrameConstants
{
	mat4 View;
	mat4 Projection;
	mat4 ViewProjection;
	mat4 InverseView;
	mat4 InverseProjection;
	mat4 InverseViewProjection;
	vec4 CameraPosition;      // xyz position, w elapsed seconds
	vec4 ViewportSize;        // width, height, 1 / width, 1 / height
	vec4 SunDirection;        // xyz direction the light travels, w intensity
	vec4 SunColor;            // rgb linear color, w 1 when the sun casts shadows
	mat4 CascadeViewProjection[CASCADE_COUNT];
	vec4 CascadeSplits;       // view distance at the far edge of each cascade
	vec4 CascadeTexelSizes;   // world size of one shadow texel in each cascade
	vec4 ShadowParams;        // 1 / resolution, depth bias, normal bias in texels, filter radius in texels
	vec4 EnvironmentParams;   // ibl intensity, specular mip count, sky rotation radians, sky visible
	vec4 BackgroundColor;     // rgb used when the sky is hidden
	vec4 SsaoParams;          // radius, intensity, bias, enabled
	vec4 LightInfo;           // x light count
	vec4 Lights[MAX_LIGHTS * 4];
} uFrame;

// Per-draw values. 128 bytes, the guaranteed push constant size.
layout(push_constant) uniform DrawConstants
{
	mat4 Model;
	vec4 BaseColor;
	vec4 EmissiveMetallic;    // rgb emissive, a metallic
	vec4 MaterialParams;      // roughness, normal scale, occlusion strength, alpha cutoff
	vec4 MaterialFlags;       // alpha mode (0 opaque, 1 mask, 2 blend), unlit, uv scale, unused
} uDraw;

vec3 RotateY(vec3 direction, float radians)
{
	float s = sin(radians);
	float c = cos(radians);
	return vec3(c * direction.x + s * direction.z, direction.y, -s * direction.x + c * direction.z);
}

float LinearizeDepth(float depth)
{
	vec4 view = uFrame.InverseProjection * vec4(0.0, 0.0, depth, 1.0);
	return -view.z / view.w;
}

// Texture coordinates have (0, 0) at the top-left. Clip-space +Y is up (NVRHI flips the Vulkan viewport).
vec2 ClipToUv(vec2 ndc)
{
	return vec2(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5);
}

vec2 UvToClip(vec2 uv)
{
	return vec2(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
}

vec3 ViewPositionFromDepth(vec2 uv, float depth)
{
	vec4 clip = vec4(UvToClip(uv), depth, 1.0);
	vec4 view = uFrame.InverseProjection * clip;
	return view.xyz / view.w;
}

// Interleaved gradient noise. Stable per pixel and cheap.
float InterleavedGradientNoise(vec2 pixel)
{
	return fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715))));
}

#endif
