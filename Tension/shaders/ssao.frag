#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

layout(location = 0) in vec2 vUv;
layout(location = 0) out float oOcclusion;

layout(set = 1, binding = 0) uniform texture2D uDepth;
layout(set = 1, binding = 1) uniform texture2D uNormals;
layout(set = 1, binding = 128) uniform sampler uPointClamp;

const int kSampleCount = 16;

// Normal-oriented hemisphere SSAO with a per-pixel rotated kernel. 1 is unoccluded.
void main()
{
	float depth = texture(sampler2D(uDepth, uPointClamp), vUv).r;
	if (depth >= 1.0)
	{
		oOcclusion = 1.0;
		return;
	}

	vec3 position = ViewPositionFromDepth(vUv, depth);
	vec3 normal = normalize(texture(sampler2D(uNormals, uPointClamp), vUv).xyz);
	float radius = uFrame.SsaoParams.x;
	float bias = uFrame.SsaoParams.z;

	float noise = InterleavedGradientNoise(gl_FragCoord.xy);
	vec3 randomVector = vec3(cos(noise * 2.0 * kPi), sin(noise * 2.0 * kPi), 0.0);
	vec3 tangent = randomVector - normal * dot(randomVector, normal);
	if (dot(tangent, tangent) < 1e-6)
		tangent = vec3(0.0, 0.0, 1.0) - normal * normal.z;
	tangent = normalize(tangent);
	vec3 bitangent = cross(normal, tangent);
	mat3 basis = mat3(tangent, bitangent, normal);

	float occlusion = 0.0;
	for (int i = 0; i < kSampleCount; ++i)
	{
		// Fibonacci hemisphere points, packed toward the center of the kernel.
		float fi = float(i) + 0.5;
		float cosTheta = sqrt(1.0 - fi / float(kSampleCount));
		float sinTheta = sqrt(1.0 - cosTheta * cosTheta);
		float phi = fi * 2.39996323;
		vec3 kernel = vec3(cos(phi) * sinTheta, sin(phi) * sinTheta, cosTheta);
		float t = fi / float(kSampleCount);
		float scale = mix(0.1, 1.0, t * t);

		vec3 samplePosition = position + basis * kernel * radius * scale;
		vec4 clip = uFrame.Projection * vec4(samplePosition, 1.0);
		vec2 sampleUv = ClipToUv(clip.xy / clip.w);
		if (sampleUv.x < 0.0 || sampleUv.y < 0.0 || sampleUv.x > 1.0 || sampleUv.y > 1.0)
			continue;

		float sceneDepth = texture(sampler2D(uDepth, uPointClamp), sampleUv).r;
		float sceneZ = ViewPositionFromDepth(sampleUv, sceneDepth).z;
		float rangeCheck = smoothstep(0.0, 1.0, radius / max(abs(position.z - sceneZ), 1e-4));
		occlusion += (sceneZ >= samplePosition.z + bias ? 1.0 : 0.0) * rangeCheck;
	}

	float visibility = 1.0 - occlusion / float(kSampleCount);
	oOcclusion = pow(clamp(visibility, 0.0, 1.0), uFrame.SsaoParams.y);
}
