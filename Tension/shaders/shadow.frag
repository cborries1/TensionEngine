#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

layout(location = 0) in vec2 vTexCoord;

layout(set = 1, binding = 0) uniform texture2D uBaseColor;
layout(set = 1, binding = 128) uniform sampler uMaterialSampler;

void main()
{
	if (uDraw.MaterialFlags.x > 0.5)
	{
		float alpha = uDraw.BaseColor.a * texture(sampler2D(uBaseColor, uMaterialSampler), vTexCoord).a;
		if (alpha < uDraw.MaterialParams.w)
			discard;
	}
}
