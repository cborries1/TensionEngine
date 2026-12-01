#version 450
#extension GL_GOOGLE_include_directive : require
#include "lighting.glsl"

layout(location = 0) in vec3 vWorldPosition;
layout(location = 1) in vec3 vNormal;
layout(location = 2) in vec4 vTangent;
layout(location = 3) in vec2 vTexCoord;

layout(location = 0) out vec4 oColor;

layout(set = 1, binding = 0) uniform texture2D uBaseColor;
layout(set = 1, binding = 1) uniform texture2D uMetallicRoughness;
layout(set = 1, binding = 2) uniform texture2D uNormalMap;
layout(set = 1, binding = 3) uniform texture2D uOcclusion;
layout(set = 1, binding = 4) uniform texture2D uEmissive;
layout(set = 1, binding = 128) uniform sampler uMaterialSampler;

void main()
{
	// Base color and emissive textures are sRGB and decoded by the sampler.
	vec4 baseSample = texture(sampler2D(uBaseColor, uMaterialSampler), vTexCoord);
	vec3 albedo = uDraw.BaseColor.rgb * baseSample.rgb;
	float alpha = uDraw.BaseColor.a * baseSample.a;
	int alphaMode = int(uDraw.MaterialFlags.x + 0.5);
	if (alphaMode == 1 && alpha < uDraw.MaterialParams.w)
		discard;
	if (alphaMode != 2)
		alpha = 1.0;

	vec3 emissive = uDraw.EmissiveMetallic.rgb * texture(sampler2D(uEmissive, uMaterialSampler), vTexCoord).rgb;
	if (uDraw.MaterialFlags.y > 0.5)
	{
		oColor = vec4(albedo + emissive, alpha);
		return;
	}

	vec4 metalRough = texture(sampler2D(uMetallicRoughness, uMaterialSampler), vTexCoord);
	float metallic = clamp(uDraw.EmissiveMetallic.a * metalRough.b, 0.0, 1.0);
	float roughness = clamp(uDraw.MaterialParams.x * metalRough.g, 0.045, 1.0);
	float occlusionSample = texture(sampler2D(uOcclusion, uMaterialSampler), vTexCoord).r;
	float occlusion = 1.0 + uDraw.MaterialParams.z * (occlusionSample - 1.0);

	vec3 n = normalize(vNormal);
	if (!gl_FrontFacing)
		n = -n;
	vec3 geometricNormal = n;
	// Normal mapping needs a tangent that is not parallel to the normal. Without one the surface
	// keeps its interpolated normal.
	vec3 projectedTangent = vTangent.xyz - n * dot(n, vTangent.xyz);
	if (dot(projectedTangent, projectedTangent) > 1e-6)
	{
		vec3 t = normalize(projectedTangent);
		vec3 b = cross(n, t) * (vTangent.w < 0.0 ? -1.0 : 1.0);
		vec3 tangentNormal = texture(sampler2D(uNormalMap, uMaterialSampler), vTexCoord).xyz * 2.0 - 1.0;
		tangentNormal.xy *= uDraw.MaterialParams.y;
		n = normalize(mat3(t, b, n) * tangentNormal);
	}

	SurfaceData surface;
	surface.Position = vWorldPosition;
	surface.Normal = n;
	surface.View = normalize(uFrame.CameraPosition.xyz - vWorldPosition);
	surface.Albedo = albedo;
	surface.Metallic = metallic;
	surface.Roughness = roughness;
	surface.Occlusion = occlusion;

	vec2 screenUv = gl_FragCoord.xy * uFrame.ViewportSize.zw;
	float screenOcclusion = 1.0;
	if (uFrame.SsaoParams.w > 0.5 && alphaMode != 2)
		screenOcclusion = texture(sampler2D(uAmbientOcclusion, uLinearClamp), screenUv).r;

	vec3 color = emissive;
	vec3 sunDirection = -normalize(uFrame.SunDirection.xyz);
	if (uFrame.SunDirection.w > 0.0)
	{
		float shadow = SunShadow(vWorldPosition, geometricNormal, sunDirection, gl_FragCoord.xy);
		color += EvaluateLight(surface, sunDirection, uFrame.SunColor.rgb * uFrame.SunDirection.w) * shadow;
	}
	color += EvaluatePunctualLights(surface);
	color += EvaluateAmbient(surface, screenOcclusion);

	oColor = vec4(color, alpha);
}
