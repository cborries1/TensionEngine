#version 450

layout(location = 0) in vec2 aPosition;
layout(location = 1) in vec2 aTexCoord;
layout(location = 2) in vec4 aColor;

layout(location = 0) out vec4 vColor;
layout(location = 1) out vec2 vTexCoord;

layout(push_constant) uniform ImGuiConstants
{
	vec4 ScaleTranslate; // xy scale, zw translate
} uImGui;

void main()
{
	vColor = aColor;
	vTexCoord = aTexCoord;
	gl_Position = vec4(aPosition * uImGui.ScaleTranslate.xy + uImGui.ScaleTranslate.zw, 0.0, 1.0);
}
