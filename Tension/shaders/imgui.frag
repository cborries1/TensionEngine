#version 450

layout(location = 0) in vec4 vColor;
layout(location = 1) in vec2 vTexCoord;

layout(location = 0) out vec4 oColor;

layout(set = 0, binding = 0) uniform texture2D uTexture;
layout(set = 0, binding = 128) uniform sampler uSampler;

void main()
{
	oColor = vColor * texture(sampler2D(uTexture, uSampler), vTexCoord);
}
