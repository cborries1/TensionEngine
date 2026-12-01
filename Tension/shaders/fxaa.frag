#version 450

layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;

layout(set = 0, binding = 0) uniform texture2D uSource;
layout(set = 0, binding = 128) uniform sampler uLinearClamp;

layout(push_constant) uniform FxaaConstants
{
	vec4 Params; // xy texel size, z enabled
} uFxaa;

// FXAA 3.11 (quality preset 12) after the public-domain reference by Timothy Lottes.
// The tonemap pass stores perceptual luma in alpha.
float Luma(vec2 uv)
{
	return texture(sampler2D(uSource, uLinearClamp), uv).a;
}

void main()
{
	vec4 center = texture(sampler2D(uSource, uLinearClamp), vUv);
	if (uFxaa.Params.z < 0.5)
	{
		oColor = vec4(center.rgb, 1.0);
		return;
	}

	vec2 texel = uFxaa.Params.xy;
	float lumaM = center.a;
	float lumaS = Luma(vUv + vec2(0.0, texel.y));
	float lumaE = Luma(vUv + vec2(texel.x, 0.0));
	float lumaN = Luma(vUv - vec2(0.0, texel.y));
	float lumaW = Luma(vUv - vec2(texel.x, 0.0));

	float rangeMax = max(max(max(lumaS, lumaE), max(lumaN, lumaW)), lumaM);
	float rangeMin = min(min(min(lumaS, lumaE), min(lumaN, lumaW)), lumaM);
	float range = rangeMax - rangeMin;
	if (range < max(0.0312, rangeMax * 0.125))
	{
		oColor = vec4(center.rgb, 1.0);
		return;
	}

	float lumaNW = Luma(vUv + vec2(-texel.x, -texel.y));
	float lumaSE = Luma(vUv + vec2(texel.x, texel.y));
	float lumaNE = Luma(vUv + vec2(texel.x, -texel.y));
	float lumaSW = Luma(vUv + vec2(-texel.x, texel.y));

	float lumaNS = lumaN + lumaS;
	float lumaWE = lumaW + lumaE;
	float edgeHorz = abs(-2.0 * lumaW + lumaNW + lumaSW) + abs(-2.0 * lumaM + lumaNS) * 2.0 +
					 abs(-2.0 * lumaE + lumaNE + lumaSE);
	float edgeVert = abs(-2.0 * lumaS + lumaSW + lumaSE) + abs(-2.0 * lumaM + lumaWE) * 2.0 +
					 abs(-2.0 * lumaN + lumaNW + lumaNE);
	bool horzSpan = edgeHorz >= edgeVert;

	float subpixA = (lumaNS + lumaWE) * 2.0 + (lumaNW + lumaSW + lumaNE + lumaSE);
	float subpixB = subpixA / 12.0 - lumaM;
	float subpixC = clamp(abs(subpixB) / range, 0.0, 1.0);
	float subpixD = (-2.0 * subpixC + 3.0) * subpixC * subpixC;
	float subpixH = subpixD * subpixD * 0.75;

	float luma1 = horzSpan ? lumaN : lumaW;
	float luma2 = horzSpan ? lumaS : lumaE;
	float gradient1 = luma1 - lumaM;
	float gradient2 = luma2 - lumaM;
	bool steepest1 = abs(gradient1) >= abs(gradient2);
	float gradientScaled = 0.25 * max(abs(gradient1), abs(gradient2));

	float stepLength = horzSpan ? texel.y : texel.x;
	float lumaLocalAverage;
	if (steepest1)
	{
		stepLength = -stepLength;
		lumaLocalAverage = 0.5 * (luma1 + lumaM);
	}
	else
		lumaLocalAverage = 0.5 * (luma2 + lumaM);

	vec2 edgeUv = vUv;
	if (horzSpan)
		edgeUv.y += stepLength * 0.5;
	else
		edgeUv.x += stepLength * 0.5;

	vec2 offset = horzSpan ? vec2(texel.x, 0.0) : vec2(0.0, texel.y);
	vec2 uv1 = edgeUv - offset;
	vec2 uv2 = edgeUv + offset;
	float lumaEnd1 = Luma(uv1) - lumaLocalAverage;
	float lumaEnd2 = Luma(uv2) - lumaLocalAverage;
	bool reached1 = abs(lumaEnd1) >= gradientScaled;
	bool reached2 = abs(lumaEnd2) >= gradientScaled;

	const float steps[10] = float[](1.0, 1.0, 1.5, 2.0, 2.0, 2.0, 2.0, 4.0, 8.0, 8.0);
	for (int i = 0; i < 10 && !(reached1 && reached2); ++i)
	{
		if (!reached1)
		{
			uv1 -= offset * steps[i];
			lumaEnd1 = Luma(uv1) - lumaLocalAverage;
			reached1 = abs(lumaEnd1) >= gradientScaled;
		}
		if (!reached2)
		{
			uv2 += offset * steps[i];
			lumaEnd2 = Luma(uv2) - lumaLocalAverage;
			reached2 = abs(lumaEnd2) >= gradientScaled;
		}
	}

	float distance1 = horzSpan ? vUv.x - uv1.x : vUv.y - uv1.y;
	float distance2 = horzSpan ? uv2.x - vUv.x : uv2.y - vUv.y;
	bool direction1 = distance1 < distance2;
	float distanceFinal = min(distance1, distance2);
	float edgeLength = distance1 + distance2;
	float pixelOffset = -distanceFinal / edgeLength + 0.5;

	bool centerSmaller = lumaM < lumaLocalAverage;
	bool correctVariation = ((direction1 ? lumaEnd1 : lumaEnd2) < 0.0) != centerSmaller;
	float finalOffset = max(correctVariation ? pixelOffset : 0.0, subpixH);

	vec2 finalUv = vUv;
	if (horzSpan)
		finalUv.y += finalOffset * stepLength;
	else
		finalUv.x += finalOffset * stepLength;
	oColor = vec4(texture(sampler2D(uSource, uLinearClamp), finalUv).rgb, 1.0);
}
