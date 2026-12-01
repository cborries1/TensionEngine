#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

layout(location = 0) in vec2 vUv;
layout(location = 0) out float oOcclusion;

layout(set = 1, binding = 0) uniform texture2D uSource;
layout(set = 1, binding = 1) uniform texture2D uDepth;
layout(set = 1, binding = 128) uniform sampler uPointClamp;

// uDraw.BaseColor.xy is the texel step.
// Depth-aware separable blur. Edges between near and far surfaces keep their occlusion.
void main()
{
	float centerDepth = LinearizeDepth(texture(sampler2D(uDepth, uPointClamp), vUv).r);
	float sum = 0.0;
	float weightSum = 0.0;
	for (int i = -4; i <= 4; ++i)
	{
		vec2 uv = vUv + uDraw.BaseColor.xy * float(i);
		float sampleDepth = LinearizeDepth(texture(sampler2D(uDepth, uPointClamp), uv).r);
		float spatial = exp(-float(i * i) / 8.0);
		float depthWeight = exp(-abs(sampleDepth - centerDepth) * 8.0 / max(centerDepth, 0.1));
		float weight = spatial * depthWeight;
		sum += texture(sampler2D(uSource, uPointClamp), uv).r * weight;
		weightSum += weight;
	}
	oOcclusion = sum / max(weightSum, 1e-4);
}
