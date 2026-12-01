#version 450

layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;

layout(set = 0, binding = 0) uniform texture2D uSource;
layout(set = 0, binding = 128) uniform sampler uLinearClamp;

layout(push_constant) uniform BloomConstants
{
	vec4 Params; // xy source texel size, z filter radius in texels
} uBloom;

// 3x3 tent upsample. The pipeline blends the result additively into the larger mip.
void main()
{
	vec2 d = uBloom.Params.xy * uBloom.Params.z;
	vec3 sum = texture(sampler2D(uSource, uLinearClamp), vUv).rgb * 4.0;
	sum += texture(sampler2D(uSource, uLinearClamp), vUv + vec2(-d.x, 0.0)).rgb * 2.0;
	sum += texture(sampler2D(uSource, uLinearClamp), vUv + vec2(d.x, 0.0)).rgb * 2.0;
	sum += texture(sampler2D(uSource, uLinearClamp), vUv + vec2(0.0, -d.y)).rgb * 2.0;
	sum += texture(sampler2D(uSource, uLinearClamp), vUv + vec2(0.0, d.y)).rgb * 2.0;
	sum += texture(sampler2D(uSource, uLinearClamp), vUv + vec2(-d.x, -d.y)).rgb;
	sum += texture(sampler2D(uSource, uLinearClamp), vUv + vec2(d.x, -d.y)).rgb;
	sum += texture(sampler2D(uSource, uLinearClamp), vUv + vec2(-d.x, d.y)).rgb;
	sum += texture(sampler2D(uSource, uLinearClamp), vUv + vec2(d.x, d.y)).rgb;
	oColor = vec4(sum / 16.0, 1.0);
}
