#pragma once

namespace Tension
{

	inline constexpr const char* kDepthVertexShader = R"glsl(
#version 450
layout(location = 0) in vec3 aPosition;
layout(set = 0, binding = 256, std140) uniform FrameUniforms
{
	mat4 viewProjection;
	mat4 shadowViewProjection;
	mat4 inverseProjection;
	vec4 cameraPosition;
	vec4 lightDirection;
	vec4 lightColor;
	vec4 shadowParams;
	vec4 pcfTaps[16];
	vec4 ssaoSamples[32];
	vec4 ssaoParams;
	vec4 frameParams;
} uFrame;
layout(push_constant) uniform DrawPush
{
	mat4 model;
	vec4 baseColor;
	vec4 emissiveMetallic;
	vec4 roughnessOcclusion;
	vec4 alpha;
} uDraw;
void main()
{
	gl_Position = uFrame.shadowViewProjection * uDraw.model * vec4(aPosition, 1.0);
}
)glsl";

	inline constexpr const char* kDepthFragmentShader = R"glsl(
#version 450
void main()
{
}
)glsl";

	inline constexpr const char* kGeometryVertexShader = R"glsl(
#version 450
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aTangent;
layout(location = 3) in vec2 aTexCoord;
layout(location = 0) out vec3 vWorld;
layout(location = 1) out vec3 vNormal;
layout(location = 2) out vec4 vTangent;
layout(location = 3) out vec2 vUv;
layout(set = 0, binding = 256, std140) uniform FrameUniforms
{
	mat4 viewProjection;
	mat4 shadowViewProjection;
	mat4 inverseProjection;
	vec4 cameraPosition;
	vec4 lightDirection;
	vec4 lightColor;
	vec4 shadowParams;
	vec4 pcfTaps[16];
	vec4 ssaoSamples[32];
	vec4 ssaoParams;
	vec4 frameParams;
} uFrame;
layout(push_constant) uniform DrawPush
{
	mat4 model;
	vec4 baseColor;
	vec4 emissiveMetallic;
	vec4 roughnessOcclusion;
	vec4 alpha;
} uDraw;
void main()
{
	vec4 world = uDraw.model * vec4(aPosition, 1.0);
	vWorld = world.xyz;
	mat3 normalMatrix = mat3(uDraw.model);
	vNormal = normalMatrix * aNormal;
	vTangent = vec4(normalMatrix * aTangent.xyz, aTangent.w);
	vUv = aTexCoord;
	gl_Position = uFrame.viewProjection * world;
}
)glsl";

	inline constexpr const char* kGeometryFragmentShader = R"glsl(
#version 450
layout(location = 0) in vec3 vWorld;
layout(location = 1) in vec3 vNormal;
layout(location = 2) in vec4 vTangent;
layout(location = 3) in vec2 vUv;
layout(location = 0) out vec4 oDirect;
layout(location = 1) out vec4 oIndirect;
layout(location = 2) out vec4 oNormal;
layout(set = 0, binding = 256, std140) uniform FrameUniforms
{
	mat4 viewProjection;
	mat4 shadowViewProjection;
	mat4 inverseProjection;
	vec4 cameraPosition;
	vec4 lightDirection;
	vec4 lightColor;
	vec4 shadowParams;
	vec4 pcfTaps[16];
	vec4 ssaoSamples[32];
	vec4 ssaoParams;
	vec4 frameParams;
} uFrame;
layout(push_constant) uniform DrawPush
{
	mat4 model;
	vec4 baseColor;
	vec4 emissiveMetallic;
	vec4 roughnessOcclusion;
	vec4 alpha;
} uDraw;
layout(set = 1, binding = 0) uniform texture2D uBaseColor;
layout(set = 1, binding = 1) uniform texture2D uMetallicRoughness;
layout(set = 1, binding = 2) uniform texture2D uNormalMap;
layout(set = 1, binding = 3) uniform texture2D uOcclusion;
layout(set = 1, binding = 4) uniform texture2D uEmissive;
layout(set = 1, binding = 5) uniform textureCube uIrradiance;
layout(set = 1, binding = 6) uniform textureCube uSpecular;
layout(set = 1, binding = 7) uniform texture2D uBrdfLut;
layout(set = 1, binding = 8) uniform texture2D uShadowMap;
layout(set = 1, binding = 128) uniform sampler uMaterialSampler;
layout(set = 1, binding = 129) uniform sampler uIblSampler;
layout(set = 1, binding = 130) uniform sampler uShadowSampler;

const float kPi = 3.14159265359;

float DistributionGgx(float nDotH, float roughness)
{
	float alpha = max(roughness * roughness, 0.0001);
	float alpha2 = alpha * alpha;
	float denom = nDotH * nDotH * (alpha2 - 1.0) + 1.0;
	return alpha2 / (kPi * denom * denom);
}

float GeometrySchlick(float nDot, float k)
{
	return nDot / (nDot * (1.0 - k) + k + 0.000001);
}

float GeometrySmith(float nDotV, float nDotL, float roughness)
{
	float remapped = roughness + 1.0;
	float k = (remapped * remapped) / 8.0;
	return GeometrySchlick(nDotV, k) * GeometrySchlick(nDotL, k);
}

vec3 FresnelSchlick(float cosTheta, vec3 f0)
{
	return f0 + (1.0 - f0) * pow(1.0 - clamp(cosTheta, 0.0, 1.0), 5.0);
}

vec3 FresnelSchlickRoughness(float cosTheta, vec3 f0, float roughness)
{
	return f0 + (max(vec3(1.0 - roughness), f0) - f0) * pow(1.0 - clamp(cosTheta, 0.0, 1.0), 5.0);
}

float DecodeSrgb(float encoded)
{
	if (encoded <= 0.04045)
		return encoded / 12.92;
	return pow((encoded + 0.055) / 1.055, 2.4);
}

vec3 DecodeSrgbColor(vec3 encoded)
{
	return vec3(DecodeSrgb(encoded.r), DecodeSrgb(encoded.g), DecodeSrgb(encoded.b));
}

float ShadowVisibility(vec3 worldPosition, vec3 normal)
{
	vec3 biased = worldPosition + normalize(normal) * uFrame.shadowParams.x;
	vec4 clipPos = uFrame.shadowViewProjection * vec4(biased, 1.0);
	vec3 ndc = clipPos.xyz / clipPos.w;
	vec2 uv = ndc.xy * 0.5 + 0.5;
	float receiver = ndc.z;
	if (uv.x < 0.0 || uv.y < 0.0 || uv.x > 1.0 || uv.y > 1.0 || receiver < 0.0 || receiver > 1.0)
		return 1.0;

	float resolution = max(uFrame.shadowParams.y, 1.0);
	vec2 texel = vec2(1.0) / resolution;
	int taps = int(uFrame.frameParams.x + 0.5);
	float depthBias = uFrame.lightColor.w;
	float lightSize = uFrame.shadowParams.z;
	float maxSoftness = uFrame.shadowParams.w;
	float blockerSum = 0.0;
	float blockerWeight = 0.0;
	for (int i = 0; i < taps; ++i)
	{
		vec2 sampleUv = uv + uFrame.pcfTaps[i].xy * maxSoftness * texel;
		float mapDepth = texture(sampler2D(uShadowMap, uShadowSampler), sampleUv).r;
		if (mapDepth + depthBias < receiver)
		{
			blockerSum += mapDepth * uFrame.pcfTaps[i].z;
			blockerWeight += uFrame.pcfTaps[i].z;
		}
	}

	float penumbra = 0.0;
	if (blockerWeight > 0.0 && lightSize > 0.0)
	{
		float blocker = blockerSum / blockerWeight;
		penumbra = min(lightSize * max(receiver - blocker, 0.0) / max(blocker, 0.0001), maxSoftness);
	}

	float lit = 0.0;
	for (int i = 0; i < taps; ++i)
	{
		vec2 sampleUv = uv + uFrame.pcfTaps[i].xy * penumbra * texel;
		float mapDepth = texture(sampler2D(uShadowMap, uShadowSampler), sampleUv).r;
		float visibility = mapDepth + depthBias < receiver ? 0.0 : 1.0;
		lit += visibility * uFrame.pcfTaps[i].z;
	}
	return lit;
}

void main()
{
	vec4 baseSample = texture(sampler2D(uBaseColor, uMaterialSampler), vUv);
	vec3 albedo = uDraw.baseColor.rgb * DecodeSrgbColor(baseSample.rgb);
	float alpha = uDraw.baseColor.a * baseSample.a;
	if (uDraw.alpha.x > 0.5 && uDraw.alpha.x < 1.5 && alpha < uDraw.alpha.y)
		discard;

	vec3 metalSample = texture(sampler2D(uMetallicRoughness, uMaterialSampler), vUv).rgb;
	float metallic = clamp(uDraw.emissiveMetallic.a * metalSample.b, 0.0, 1.0);
	float roughness = clamp(uDraw.roughnessOcclusion.x * metalSample.g, 0.0, 1.0);
	float occlusionSample = texture(sampler2D(uOcclusion, uMaterialSampler), vUv).r;
	float occlusion = 1.0 + uDraw.roughnessOcclusion.z * (occlusionSample - 1.0);
	vec3 emission = uDraw.emissiveMetallic.rgb * DecodeSrgbColor(texture(sampler2D(uEmissive, uMaterialSampler), vUv).rgb);

	if (uDraw.roughnessOcclusion.w > 0.5)
	{
		oDirect = vec4(albedo, alpha);
		oIndirect = vec4(0.0, 0.0, 0.0, alpha);
		oNormal = vec4(normalize(vNormal), 1.0);
		return;
	}

	vec3 n = normalize(vNormal);
	vec3 tangent = normalize(vTangent.xyz);
	vec3 bitangent = normalize(cross(n, tangent) * vTangent.w);
	vec3 tangentNormal = texture(sampler2D(uNormalMap, uMaterialSampler), vUv).xyz * 2.0 - 1.0;
	tangentNormal.xy *= uDraw.roughnessOcclusion.y;
	n = normalize(mat3(tangent, bitangent, n) * tangentNormal);

	vec3 v = normalize(uFrame.cameraPosition.xyz - vWorld);
	vec3 l = normalize(-uFrame.lightDirection.xyz);
	float nDotL = max(dot(n, l), 0.0);
	float nDotV = max(dot(n, v), 0.0);
	float shadow = ShadowVisibility(vWorld, n);
	vec3 f0 = mix(vec3(0.04), albedo, metallic);
	vec3 radiance = uFrame.lightColor.rgb * uFrame.lightDirection.w;
	vec3 direct = emission;
	if (nDotL > 0.0 && shadow > 0.0)
	{
		vec3 h = normalize(v + l);
		float nDotH = max(dot(n, h), 0.0);
		float vDotH = max(dot(v, h), 0.0);
		float d = DistributionGgx(nDotH, roughness);
		float g = GeometrySmith(nDotV, nDotL, roughness);
		vec3 f = FresnelSchlick(vDotH, f0);
		vec3 specular = (d * g * f) / (4.0 * max(nDotV, 0.0001) * max(nDotL, 0.0001));
		vec3 diffuse = (1.0 - f) * (1.0 - metallic) * albedo / kPi;
		direct += (diffuse + specular) * radiance * nDotL * shadow;
	}

	vec3 kS = FresnelSchlickRoughness(nDotV, f0, roughness);
	vec3 kD = (1.0 - kS) * (1.0 - metallic);
	vec3 irradiance = texture(samplerCube(uIrradiance, uIblSampler), n).rgb;
	vec3 reflection = reflect(-v, n);
	float specularMips = max(uFrame.frameParams.y - 1.0, 0.0);
	vec3 prefiltered = textureLod(samplerCube(uSpecular, uIblSampler), reflection, roughness * specularMips).rgb;
	vec2 brdf = texture(sampler2D(uBrdfLut, uIblSampler), vec2(nDotV, roughness)).rg;
	vec3 indirect = (kD * albedo * irradiance + prefiltered * (f0 * brdf.x + brdf.y)) * occlusion;

	oDirect = vec4(direct, alpha);
	oIndirect = vec4(indirect, alpha);
	oNormal = vec4(n, 1.0);
}
)glsl";

	inline constexpr const char* kFullscreenVertexShader = R"glsl(
#version 450
layout(location = 0) out vec2 vUv;
void main()
{
	vec2 position = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
	vUv = position;
	gl_Position = vec4(position * 2.0 - 1.0, 0.0, 1.0);
}
)glsl";

	inline constexpr const char* kSsaoFragmentShader = R"glsl(
#version 450
layout(location = 0) in vec2 vUv;
layout(location = 0) out float oOcclusion;
layout(set = 0, binding = 256, std140) uniform FrameUniforms
{
	mat4 viewProjection;
	mat4 shadowViewProjection;
	mat4 inverseProjection;
	vec4 cameraPosition;
	vec4 lightDirection;
	vec4 lightColor;
	vec4 shadowParams;
	vec4 pcfTaps[16];
	vec4 ssaoSamples[32];
	vec4 ssaoParams;
	vec4 frameParams;
} uFrame;
layout(set = 1, binding = 0) uniform texture2D uDepth;
layout(set = 1, binding = 1) uniform texture2D uNormal;
layout(set = 1, binding = 128) uniform sampler uClamp;

void main()
{
	float depth = texture(sampler2D(uDepth, uClamp), vUv).r;
	vec4 clipPos = vec4(vUv * 2.0 - 1.0, depth, 1.0);
	vec4 view = uFrame.inverseProjection * clipPos;
	view /= view.w;
	vec3 normal = normalize(texture(sampler2D(uNormal, uClamp), vUv).xyz);
	vec3 tangentSeed = vec3(1.0, 0.0, 0.0);
	vec3 tangent = normalize(tangentSeed - normal * dot(normal, tangentSeed));
	vec3 bitangent = cross(normal, tangent);
	int sampleCount = int(uFrame.ssaoParams.w + 0.5);
	float radius = uFrame.ssaoParams.x;
	float bias = uFrame.ssaoParams.y;
	float power = uFrame.ssaoParams.z;
	float blocked = 0.0;
	for (int i = 0; i < sampleCount; ++i)
	{
		vec3 offset = (tangent * uFrame.ssaoSamples[i].x + bitangent * uFrame.ssaoSamples[i].y + normal * uFrame.ssaoSamples[i].z) * radius;
		vec3 position = view.xyz + offset;
		vec4 sampleClip = inverse(uFrame.inverseProjection) * vec4(position, 1.0);
		sampleClip.xyz /= sampleClip.w;
		vec2 sampleUv = sampleClip.xy * 0.5 + 0.5;
		if (sampleUv.x < 0.0 || sampleUv.y < 0.0 || sampleUv.x >= 1.0 || sampleUv.y >= 1.0)
			continue;
		float storedDepth = texture(sampler2D(uDepth, uClamp), sampleUv).r;
		vec4 storedClip = vec4(sampleUv * 2.0 - 1.0, storedDepth, 1.0);
		vec4 storedView = uFrame.inverseProjection * storedClip;
		storedView /= storedView.w;
		float range = 1.0 - clamp(abs(view.z - storedView.z) / radius, 0.0, 1.0);
		if (storedView.z >= position.z + bias)
			blocked += range;
	}
	float average = sampleCount > 0 ? blocked / float(sampleCount) : 0.0;
	oOcclusion = pow(clamp(average, 0.0, 1.0), power);
}
)glsl";

	inline constexpr const char* kBlurFragmentShader = R"glsl(
#version 450
layout(location = 0) in vec2 vUv;
layout(location = 0) out float oOcclusion;
layout(set = 0, binding = 0) uniform texture2D uOcclusion;
layout(set = 0, binding = 1) uniform texture2D uDepth;
layout(set = 0, binding = 128) uniform sampler uClamp;
layout(push_constant) uniform BlurPush
{
	vec4 params;
} uBlur;
void main()
{
	vec2 texel = uBlur.params.xy;
	float depthSigma = max(uBlur.params.z, 0.001);
	float centerDepth = texture(sampler2D(uDepth, uClamp), vUv).r;
	float sum = 0.0;
	float weightSum = 0.0;
	for (int y = -2; y <= 2; ++y)
	{
		for (int x = -2; x <= 2; ++x)
		{
			vec2 uv = vUv + vec2(x, y) * texel;
			float spatial = exp(-float(x * x + y * y) / (2.0 * 1.5 * 1.5));
			float sampleDepth = texture(sampler2D(uDepth, uClamp), uv).r;
			float depthDelta = centerDepth - sampleDepth;
			float depthWeight = exp(-(depthDelta * depthDelta) / (2.0 * depthSigma * depthSigma));
			float weight = spatial * depthWeight;
			sum += texture(sampler2D(uOcclusion, uClamp), uv).r * weight;
			weightSum += weight;
		}
	}
	oOcclusion = weightSum > 0.0 ? sum / weightSum : texture(sampler2D(uOcclusion, uClamp), vUv).r;
}
)glsl";

	inline constexpr const char* kTonemapFragmentShader = R"glsl(
#version 450
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;
layout(set = 0, binding = 0) uniform texture2D uDirect;
layout(set = 0, binding = 1) uniform texture2D uIndirect;
layout(set = 0, binding = 2) uniform texture2D uOcclusion;
layout(set = 0, binding = 128) uniform sampler uClamp;
layout(push_constant) uniform TonemapPush
{
	vec4 params;
} uTonemap;

vec3 Aces(vec3 value)
{
	const float a = 2.51;
	const float b = 0.03;
	const float c = 2.43;
	const float d = 0.59;
	const float e = 0.14;
	return clamp((value * (a * value + b)) / (value * (c * value + d) + e), 0.0, 1.0);
}

vec3 EncodeSrgb(vec3 linear)
{
	bvec3 cutoff = lessThanEqual(linear, vec3(0.0031308));
	vec3 lower = linear * 12.92;
	vec3 upper = 1.055 * pow(linear, vec3(1.0 / 2.4)) - 0.055;
	return mix(upper, lower, cutoff);
}

void main()
{
	vec3 direct = texture(sampler2D(uDirect, uClamp), vUv).rgb;
	vec3 indirect = texture(sampler2D(uIndirect, uClamp), vUv).rgb;
	float occlusion = texture(sampler2D(uOcclusion, uClamp), vUv).r;
	vec3 hdr = direct + indirect * (1.0 - occlusion);
	oColor = vec4(EncodeSrgb(Aces(hdr * max(uTonemap.params.x, 0.0))), 1.0);
}
)glsl";

} // namespace Tension
