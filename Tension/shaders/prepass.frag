#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

layout(location = 0) in vec3 vWorldPosition;
layout(location = 1) in vec3 vNormal;
layout(location = 2) in vec4 vTangent;
layout(location = 3) in vec2 vTexCoord;

layout(location = 0) out vec4 oNormal;

layout(set = 1, binding = 0) uniform texture2D uBaseColor;
layout(set = 1, binding = 2) uniform texture2D uNormalMap;
layout(set = 1, binding = 128) uniform sampler uMaterialSampler;

// Writes the view-space surface normal that SSAO reads.
void main()
{
	if (uDraw.MaterialFlags.x > 0.5)
	{
		float alpha = uDraw.BaseColor.a * texture(sampler2D(uBaseColor, uMaterialSampler), vTexCoord).a;
		if (alpha < uDraw.MaterialParams.w)
			discard;
	}

	vec3 n = normalize(vNormal);
	if (!gl_FrontFacing)
		n = -n;
	vec3 viewNormal = normalize(mat3(uFrame.View) * n);
	oNormal = vec4(viewNormal, 1.0);
}
