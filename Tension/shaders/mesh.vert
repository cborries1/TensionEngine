#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aTangent;
layout(location = 3) in vec2 aTexCoord;

layout(location = 0) out vec3 vWorldPosition;
layout(location = 1) out vec3 vNormal;
layout(location = 2) out vec4 vTangent;
layout(location = 3) out vec2 vTexCoord;

// The prepass and the forward pass must produce identical depth for the LessOrEqual test.
invariant gl_Position;

void main()
{
	vec4 world = uDraw.Model * vec4(aPosition, 1.0);
	// Non-uniform scale needs the inverse transpose to keep normals perpendicular to surfaces.
	mat3 normalMatrix = transpose(inverse(mat3(uDraw.Model)));
	vWorldPosition = world.xyz;
	vNormal = normalMatrix * aNormal;
	vTangent = vec4(mat3(uDraw.Model) * aTangent.xyz, aTangent.w);
	vTexCoord = aTexCoord * uDraw.MaterialFlags.z;
	gl_Position = uFrame.ViewProjection * world;
}
