#version 450

layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;

layout(set = 0, binding = 0) uniform texture2D uSource;
layout(set = 0, binding = 128) uniform sampler uLinearClamp;

layout(push_constant) uniform BloomConstants
{
	vec4 Params; // xy source texel size, z 1 on the first pass
} uBloom;

vec3 Fetch(vec2 offset)
{
	return texture(sampler2D(uSource, uLinearClamp), vUv + offset * uBloom.Params.xy).rgb;
}

float KarisWeight(vec3 color)
{
	return 1.0 / (1.0 + dot(color, vec3(0.2126, 0.7152, 0.0722)));
}

// 13-tap downsample (Jimenez, "Next Generation Post Processing in Call of Duty: Advanced Warfare").
// The first pass weights each group by inverse luminance so single bright pixels do not flicker.
void main()
{
	vec3 a = Fetch(vec2(-2, -2));
	vec3 b = Fetch(vec2(0, -2));
	vec3 c = Fetch(vec2(2, -2));
	vec3 d = Fetch(vec2(-2, 0));
	vec3 e = Fetch(vec2(0, 0));
	vec3 f = Fetch(vec2(2, 0));
	vec3 g = Fetch(vec2(-2, 2));
	vec3 h = Fetch(vec2(0, 2));
	vec3 i = Fetch(vec2(2, 2));
	vec3 j = Fetch(vec2(-1, -1));
	vec3 k = Fetch(vec2(1, -1));
	vec3 l = Fetch(vec2(-1, 1));
	vec3 m = Fetch(vec2(1, 1));

	vec3 result;
	if (uBloom.Params.z > 0.5)
	{
		vec3 groups[5] = vec3[]((a + b + d + e) * 0.25, (b + c + e + f) * 0.25, (d + e + g + h) * 0.25,
							   (e + f + h + i) * 0.25, (j + k + l + m) * 0.25);
		float total = 0.0;
		result = vec3(0.0);
		for (int n = 0; n < 5; ++n)
		{
			float weight = KarisWeight(groups[n]) * (n == 4 ? 0.5 : 0.125);
			result += groups[n] * weight;
			total += weight;
		}
		result /= max(total, 1e-5);
	}
	else
	{
		result = e * 0.125;
		result += (a + c + g + i) * 0.03125;
		result += (b + d + f + h) * 0.0625;
		result += (j + k + l + m) * 0.125;
	}
	oColor = vec4(max(result, vec3(0.0)), 1.0);
}
