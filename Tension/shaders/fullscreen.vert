#version 450

layout(location = 0) out vec2 vUv;

// One triangle that covers the viewport. vUv (0, 0) is the top-left pixel.
// NVRHI flips the Vulkan viewport, so clip-space +Y is the top of the target, as in Direct3D.
void main()
{
	vec2 position = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
	vUv = vec2(position.x, 1.0 - position.y);
	gl_Position = vec4(position * 2.0 - 1.0, 0.0, 1.0);
}
