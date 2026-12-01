#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;

layout(set = 1, binding = 0) uniform texture2D uDepth;
layout(set = 1, binding = 128) uniform sampler uPointClamp;

float GridLines(vec2 coordinate, float spacing, float width)
{
	vec2 scaled = coordinate / spacing;
	vec2 derivative = fwidth(scaled);
	vec2 distanceToLine = abs(fract(scaled - 0.5) - 0.5) / max(derivative, vec2(1e-5));
	float line = min(distanceToLine.x, distanceToLine.y);
	return 1.0 - clamp(line / width, 0.0, 1.0);
}

// Infinite editor grid on the XZ plane, occluded by the scene depth.
void main()
{
	vec4 nearPoint = uFrame.InverseViewProjection * vec4(UvToClip(vUv), 0.0, 1.0);
	vec4 farPoint = uFrame.InverseViewProjection * vec4(UvToClip(vUv), 1.0, 1.0);
	vec3 rayStart = nearPoint.xyz / nearPoint.w;
	vec3 rayEnd = farPoint.xyz / farPoint.w;
	vec3 ray = rayEnd - rayStart;
	if (abs(ray.y) < 1e-6)
		discard;
	float t = -rayStart.y / ray.y;
	if (t <= 0.0 || t > 1.0)
		discard;

	vec3 world = rayStart + ray * t;
	vec4 clip = uFrame.ViewProjection * vec4(world, 1.0);
	float gridDepth = clip.z / clip.w;
	float sceneDepth = texture(sampler2D(uDepth, uPointClamp), vUv).r;
	if (gridDepth > sceneDepth + 1e-6)
		discard;

	float distanceToCamera = length(world - uFrame.CameraPosition.xyz);
	float minor = GridLines(world.xz, 1.0, 1.0);
	float major = GridLines(world.xz, 10.0, 1.5);
	float fade = 1.0 - smoothstep(20.0, 120.0, distanceToCamera);
	float minorFade = 1.0 - smoothstep(10.0, 45.0, distanceToCamera);

	vec3 color = vec3(0.55);
	float alpha = max(minor * 0.18 * minorFade, major * 0.35);

	vec2 axisDerivative = fwidth(world.xz);
	float xAxis = 1.0 - clamp(abs(world.z) / max(axisDerivative.y * 1.5, 1e-5), 0.0, 1.0);
	float zAxis = 1.0 - clamp(abs(world.x) / max(axisDerivative.x * 1.5, 1e-5), 0.0, 1.0);
	if (xAxis > 0.0)
	{
		color = mix(color, vec3(0.86, 0.26, 0.28), xAxis);
		alpha = max(alpha, xAxis * 0.85);
	}
	if (zAxis > 0.0)
	{
		color = mix(color, vec3(0.25, 0.45, 0.92), zAxis);
		alpha = max(alpha, zAxis * 0.85);
	}

	alpha *= fade;
	if (alpha <= 0.001)
		discard;
	oColor = vec4(color, alpha);
}
