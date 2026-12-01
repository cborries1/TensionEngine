#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

layout(location = 0) in vec3 vDirection;
layout(location = 0) out vec4 oColor;

layout(set = 1, binding = 0) uniform textureCube uEnvironment;
layout(set = 1, binding = 128) uniform sampler uLinearClamp;

// uDraw.BaseColor: x 1 draws a sun disk (procedural sky), y background intensity.
void main()
{
	if (uFrame.EnvironmentParams.w < 0.5)
	{
		oColor = vec4(uFrame.BackgroundColor.rgb, 1.0);
		return;
	}

	vec3 direction = normalize(vDirection);
	vec3 color = textureLod(samplerCube(uEnvironment, uLinearClamp), RotateY(direction, -uFrame.EnvironmentParams.z), 0.0).rgb;
	color *= uDraw.BaseColor.y;
	if (uDraw.BaseColor.x > 0.5 && uFrame.SunDirection.w > 0.0)
	{
		// The disk is drawn here and not baked into the environment, so surfaces are not lit by it twice.
		vec3 sun = -normalize(uFrame.SunDirection.xyz);
		float disk = smoothstep(0.99985, 0.99996, dot(direction, sun));
		color += uFrame.SunColor.rgb * uFrame.SunDirection.w * disk * 30.0;
	}
	oColor = vec4(color, 1.0);
}
