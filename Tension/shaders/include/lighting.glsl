// Metallic-roughness BRDF, cascaded soft shadows, punctual lights, and image-based light.

#ifndef TENSION_LIGHTING_GLSL
#define TENSION_LIGHTING_GLSL

#include "common.glsl"

layout(set = 2, binding = 0) uniform texture2D uAmbientOcclusion;
layout(set = 2, binding = 1) uniform texture2DArray uShadowMap;
layout(set = 2, binding = 2) uniform textureCube uIrradiance;
layout(set = 2, binding = 3) uniform textureCube uPrefiltered;
layout(set = 2, binding = 4) uniform texture2D uBrdfLut;
layout(set = 2, binding = 128) uniform sampler uLinearClamp;
layout(set = 2, binding = 129) uniform sampler uShadowCompare;

float DistributionGgx(float nDotH, float alpha)
{
	float alpha2 = alpha * alpha;
	float denom = nDotH * nDotH * (alpha2 - 1.0) + 1.0;
	return alpha2 / (kPi * denom * denom);
}

// Height-correlated Smith visibility term (already divided by 4 nDotL nDotV).
float VisibilitySmithGgx(float nDotV, float nDotL, float alpha)
{
	float alpha2 = alpha * alpha;
	float ggxV = nDotL * sqrt(nDotV * nDotV * (1.0 - alpha2) + alpha2);
	float ggxL = nDotV * sqrt(nDotL * nDotL * (1.0 - alpha2) + alpha2);
	return 0.5 / max(ggxV + ggxL, 1e-5);
}

vec3 FresnelSchlick(float cosTheta, vec3 f0)
{
	float f = pow(1.0 - clamp(cosTheta, 0.0, 1.0), 5.0);
	return f0 + (1.0 - f0) * f;
}

vec3 FresnelSchlickRoughness(float cosTheta, vec3 f0, float roughness)
{
	return f0 + (max(vec3(1.0 - roughness), f0) - f0) * pow(1.0 - clamp(cosTheta, 0.0, 1.0), 5.0);
}

struct SurfaceData
{
	vec3 Position;
	vec3 Normal;
	vec3 View;
	vec3 Albedo;
	float Metallic;
	float Roughness;
	float Occlusion;
};

vec3 EvaluateLight(SurfaceData surface, vec3 l, vec3 radiance)
{
	float nDotL = clamp(dot(surface.Normal, l), 0.0, 1.0);
	if (nDotL <= 0.0)
		return vec3(0.0);

	vec3 h = normalize(surface.View + l);
	float nDotV = max(dot(surface.Normal, surface.View), 1e-4);
	float nDotH = clamp(dot(surface.Normal, h), 0.0, 1.0);
	float vDotH = clamp(dot(surface.View, h), 0.0, 1.0);
	float alpha = max(surface.Roughness * surface.Roughness, 0.002);

	vec3 f0 = mix(vec3(0.04), surface.Albedo, surface.Metallic);
	vec3 f = FresnelSchlick(vDotH, f0);
	vec3 specular = DistributionGgx(nDotH, alpha) * VisibilitySmithGgx(nDotV, nDotL, alpha) * f;
	vec3 diffuse = (1.0 - f) * (1.0 - surface.Metallic) * surface.Albedo / kPi;
	return (diffuse + specular) * radiance * nDotL;
}

const vec2 kPoissonDisk[16] = vec2[](
	vec2(-0.94201624, -0.39906216), vec2(0.94558609, -0.76890725), vec2(-0.09418410, -0.92938870),
	vec2(0.34495938, 0.29387760), vec2(-0.91588581, 0.45771432), vec2(-0.81544232, -0.87912464),
	vec2(-0.38277543, 0.27676845), vec2(0.97484398, 0.75648379), vec2(0.44323325, -0.97511554),
	vec2(0.53742981, -0.47373420), vec2(-0.26496911, -0.41893023), vec2(0.79197514, 0.19090188),
	vec2(-0.24188840, 0.99706507), vec2(-0.81409955, 0.91437590), vec2(0.19984126, 0.78641367),
	vec2(0.14383161, -0.14100790));

float SampleCascade(int cascade, vec3 worldPosition, vec3 normal, vec3 l, vec2 pixel)
{
	float texelWorld = uFrame.CascadeTexelSizes[cascade];
	float nDotL = clamp(dot(normal, l), 0.0, 1.0);
	// The filter reaches ShadowParams.w texels across the receiver, so the offset covers that distance
	// too. It grows with the angle to the light, where a sloped receiver crosses depth fastest.
	float sinTheta = sqrt(1.0 - nDotL * nDotL);
	float offsetTexels = uFrame.ShadowParams.z + uFrame.ShadowParams.w;
	vec3 offset = normal * texelWorld * offsetTexels * mix(0.35, 1.0, sinTheta);
	vec4 clip = uFrame.CascadeViewProjection[cascade] * vec4(worldPosition + offset, 1.0);
	vec3 ndc = clip.xyz / clip.w;
	vec2 uv = ClipToUv(ndc.xy);
	if (uv.x <= 0.0 || uv.y <= 0.0 || uv.x >= 1.0 || uv.y >= 1.0 || ndc.z >= 1.0)
		return 1.0;

	float reference = ndc.z - uFrame.ShadowParams.y;
	float angle = InterleavedGradientNoise(pixel) * 2.0 * kPi;
	mat2 rotation = mat2(cos(angle), sin(angle), -sin(angle), cos(angle));
	float radius = uFrame.ShadowParams.w * uFrame.ShadowParams.x;

	float lit = 0.0;
	for (int i = 0; i < 16; ++i)
	{
		vec2 sampleUv = uv + rotation * kPoissonDisk[i] * radius;
		lit += texture(sampler2DArrayShadow(uShadowMap, uShadowCompare), vec4(sampleUv, float(cascade), reference));
	}
	return lit / 16.0;
}

float SunShadow(vec3 worldPosition, vec3 normal, vec3 l, vec2 pixel)
{
	if (uFrame.SunColor.w < 0.5)
		return 1.0;

	float viewDepth = -(uFrame.View * vec4(worldPosition, 1.0)).z;
	for (int cascade = 0; cascade < CASCADE_COUNT; ++cascade)
	{
		if (viewDepth > uFrame.CascadeSplits[cascade])
			continue;

		float shadow = SampleCascade(cascade, worldPosition, normal, l, pixel);
		// Blend into the next cascade over the last tenth of this one to hide the seam.
		float splitStart = cascade == 0 ? 0.0 : uFrame.CascadeSplits[cascade - 1];
		float blendStart = mix(splitStart, uFrame.CascadeSplits[cascade], 0.9);
		if (cascade + 1 < CASCADE_COUNT && viewDepth > blendStart)
		{
			float next = SampleCascade(cascade + 1, worldPosition, normal, l, pixel);
			float t = (viewDepth - blendStart) / max(uFrame.CascadeSplits[cascade] - blendStart, 1e-4);
			shadow = mix(shadow, next, t);
		}
		else if (cascade + 1 == CASCADE_COUNT && viewDepth > blendStart)
		{
			float t = (viewDepth - blendStart) / max(uFrame.CascadeSplits[cascade] - blendStart, 1e-4);
			shadow = mix(shadow, 1.0, t);
		}
		return shadow;
	}
	return 1.0;
}

float DistanceAttenuation(float distance, float range)
{
	float ratio = distance / max(range, 1e-4);
	float window = clamp(1.0 - ratio * ratio * ratio * ratio, 0.0, 1.0);
	return window * window / max(distance * distance, 1e-4);
}

vec3 EvaluatePunctualLights(SurfaceData surface)
{
	vec3 result = vec3(0.0);
	int count = int(uFrame.LightInfo.x + 0.5);
	for (int i = 0; i < count; ++i)
	{
		vec4 positionRange = uFrame.Lights[i * 4 + 0];
		vec4 colorIntensity = uFrame.Lights[i * 4 + 1];
		vec4 directionType = uFrame.Lights[i * 4 + 2];
		vec4 cone = uFrame.Lights[i * 4 + 3];

		vec3 toLight = positionRange.xyz - surface.Position;
		float distance = length(toLight);
		if (distance >= positionRange.w)
			continue;

		vec3 l = toLight / max(distance, 1e-4);
		float attenuation = DistanceAttenuation(distance, positionRange.w);
		if (directionType.w > 0.5)
		{
			float cosAngle = dot(-l, normalize(directionType.xyz));
			attenuation *= smoothstep(cone.y, cone.x, cosAngle);
		}
		if (attenuation <= 0.0)
			continue;

		result += EvaluateLight(surface, l, colorIntensity.rgb * colorIntensity.w * attenuation);
	}
	return result;
}

vec3 EvaluateAmbient(SurfaceData surface, float screenOcclusion)
{
	float nDotV = max(dot(surface.Normal, surface.View), 1e-4);
	vec3 f0 = mix(vec3(0.04), surface.Albedo, surface.Metallic);
	vec3 kS = FresnelSchlickRoughness(nDotV, f0, surface.Roughness);
	vec3 kD = (1.0 - kS) * (1.0 - surface.Metallic);

	float rotation = uFrame.EnvironmentParams.z;
	vec3 irradiance = texture(samplerCube(uIrradiance, uLinearClamp), RotateY(surface.Normal, -rotation)).rgb;
	vec3 reflection = reflect(-surface.View, surface.Normal);
	float mip = surface.Roughness * max(uFrame.EnvironmentParams.y - 1.0, 0.0);
	vec3 prefiltered = textureLod(samplerCube(uPrefiltered, uLinearClamp), RotateY(reflection, -rotation), mip).rgb;
	vec2 brdf = texture(sampler2D(uBrdfLut, uLinearClamp), vec2(nDotV, surface.Roughness)).rg;

	float occlusion = surface.Occlusion * screenOcclusion;
	// Specular occlusion approximation (Lagarde) so cavities do not glow with reflections.
	float specularOcclusion = clamp(pow(nDotV + occlusion, exp2(-16.0 * surface.Roughness - 1.0)) - 1.0 + occlusion, 0.0, 1.0);
	vec3 diffuse = kD * surface.Albedo * irradiance * occlusion;
	vec3 specular = prefiltered * (f0 * brdf.x + brdf.y) * specularOcclusion;
	return (diffuse + specular) * uFrame.EnvironmentParams.x;
}

#endif
