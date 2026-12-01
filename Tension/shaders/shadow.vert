#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

layout(location = 0) in vec3 aPosition;
layout(location = 3) in vec2 aTexCoord;

layout(location = 0) out vec2 vTexCoord;

// The cascade index arrives in MaterialFlags.w so the frame constants stay shared across cascades.
void main()
{
	int cascade = int(uDraw.MaterialFlags.w + 0.5);
	vTexCoord = aTexCoord * uDraw.MaterialFlags.z;
	gl_Position = uFrame.CascadeViewProjection[cascade] * (uDraw.Model * vec4(aPosition, 1.0));
}
