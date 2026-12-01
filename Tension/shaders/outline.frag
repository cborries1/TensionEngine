#version 450

layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;

layout(set = 0, binding = 0) uniform texture2D uMask;
layout(set = 0, binding = 128) uniform sampler uPointClamp;

layout(push_constant) uniform OutlineConstants
{
	vec4 TexelAndWidth; // xy texel size, z width in pixels
	vec4 Color;
} uOutline;

// Draws a band around the selected geometry mask and a faint tint over it.
void main()
{
	float center = texture(sampler2D(uMask, uPointClamp), vUv).r;
	int width = int(uOutline.TexelAndWidth.z + 0.5);
	float edge = 0.0;
	for (int y = -width; y <= width; ++y)
	{
		for (int x = -width; x <= width; ++x)
		{
			if (x * x + y * y > width * width)
				continue;
			float neighbor = texture(sampler2D(uMask, uPointClamp), vUv + vec2(x, y) * uOutline.TexelAndWidth.xy).r;
			edge = max(edge, neighbor);
		}
	}

	if (center > 0.5)
	{
		oColor = vec4(uOutline.Color.rgb, 0.06);
		return;
	}
	if (edge < 0.5)
		discard;
	oColor = vec4(uOutline.Color.rgb, uOutline.Color.a);
}
