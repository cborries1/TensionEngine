#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

layout(location = 0) out vec3 vDirection;

// Fullscreen triangle at the far plane. The world direction is interpolated per pixel.
void main()
{
	vec2 position = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2) * 2.0 - 1.0;
	vec4 world = uFrame.InverseViewProjection * vec4(position, 1.0, 1.0);
	vDirection = world.xyz / world.w - uFrame.CameraPosition.xyz;
	gl_Position = vec4(position, 1.0, 1.0);
}
