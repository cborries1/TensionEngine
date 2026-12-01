#version 450

layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;

layout(set = 0, binding = 0) uniform texture2D uScene;
layout(set = 0, binding = 1) uniform texture2D uBloom;
layout(set = 0, binding = 128) uniform sampler uLinearClamp;

layout(push_constant) uniform TonemapConstants
{
	vec4 Params; // exposure, bloom strength, tonemapper (0 ACES, 1 AgX, 2 clamp), vignette
} uTonemap;

// ACES fitted curve (Stephen Hill) with the sRGB to ACEScg input and output matrices.
vec3 TonemapAces(vec3 color)
{
	const mat3 inputMatrix = mat3(0.59719, 0.07600, 0.02840, 0.35458, 0.90834, 0.13383, 0.04823, 0.01566, 0.83777);
	const mat3 outputMatrix =
		mat3(1.60475, -0.10208, -0.00327, -0.53108, 1.10813, -0.07276, -0.07367, -0.00605, 1.07602);
	color = inputMatrix * color;
	vec3 a = color * (color + 0.0245786) - 0.000090537;
	vec3 b = color * (0.983729 * color + 0.4329510) + 0.238081;
	return clamp(outputMatrix * (a / b), 0.0, 1.0);
}

// AgX base look (Troy Sobotka) with the polynomial contrast fit by Benjamin Wrensch.
vec3 AgxContrast(vec3 x)
{
	vec3 x2 = x * x;
	vec3 x4 = x2 * x2;
	return 15.5 * x4 * x2 - 40.14 * x4 * x + 31.96 * x4 - 6.868 * x2 * x + 0.4298 * x2 + 0.1191 * x - 0.00232;
}

vec3 TonemapAgx(vec3 color)
{
	const mat3 inset = mat3(0.842479062253094, 0.0423282422610123, 0.0423756549057051, 0.0784335999999992,
							0.878468636469772, 0.0784336, 0.0792237451477643, 0.0791661274605434, 0.879142973793104);
	const mat3 outset = mat3(1.19687900512017, -0.0528968517574562, -0.0529716355144438, -0.0980208811401368,
							 1.15190312990417, -0.0980434501171241, -0.0990297440797205, -0.0989611768448433,
							 1.15107367264116);
	const float minEv = -12.47393;
	const float maxEv = 4.026069;
	color = inset * max(color, vec3(1e-10));
	color = clamp((log2(color) - minEv) / (maxEv - minEv), 0.0, 1.0);
	color = AgxContrast(color);
	color = outset * color;
	// The curve outputs display-encoded values. Decode so the sRGB encode below is not applied twice.
	return pow(max(color, vec3(0.0)), vec3(2.2));
}

vec3 EncodeSrgb(vec3 linear)
{
	vec3 lower = linear * 12.92;
	vec3 upper = 1.055 * pow(linear, vec3(1.0 / 2.4)) - 0.055;
	return mix(upper, lower, lessThanEqual(linear, vec3(0.0031308)));
}

void main()
{
	vec3 hdr = texture(sampler2D(uScene, uLinearClamp), vUv).rgb;
	vec3 bloom = texture(sampler2D(uBloom, uLinearClamp), vUv).rgb;
	hdr = mix(hdr, bloom, uTonemap.Params.y);
	hdr *= uTonemap.Params.x;

	vec3 mapped;
	int tonemapper = int(uTonemap.Params.z + 0.5);
	if (tonemapper == 0)
		mapped = TonemapAces(hdr);
	else if (tonemapper == 1)
		mapped = TonemapAgx(hdr);
	else
		mapped = clamp(hdr, 0.0, 1.0);

	vec2 centered = vUv - 0.5;
	mapped *= clamp(1.0 - uTonemap.Params.w * dot(centered, centered) * 1.5, 0.0, 1.0);

	vec3 encoded = EncodeSrgb(clamp(mapped, 0.0, 1.0));
	// FXAA reads luma from alpha.
	oColor = vec4(encoded, dot(encoded, vec3(0.299, 0.587, 0.114)));
}
