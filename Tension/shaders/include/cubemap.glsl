// Cube map face addressing and GGX sampling shared by the environment compute shaders.

#ifndef TENSION_CUBEMAP_GLSL
#define TENSION_CUBEMAP_GLSL

const float kPi = 3.14159265359;

// Face order is +X, -X, +Y, -Y, +Z, -Z, matching Vulkan cube map layers.
vec3 CubeDirection(uvec3 id, uint size)
{
	vec2 uv = (vec2(id.xy) + 0.5) / float(size) * 2.0 - 1.0;
	vec3 direction;
	switch (id.z)
	{
		case 0: direction = vec3(1.0, -uv.y, -uv.x); break;
		case 1: direction = vec3(-1.0, -uv.y, uv.x); break;
		case 2: direction = vec3(uv.x, 1.0, uv.y); break;
		case 3: direction = vec3(uv.x, -1.0, -uv.y); break;
		case 4: direction = vec3(uv.x, -uv.y, 1.0); break;
		default: direction = vec3(-uv.x, -uv.y, -1.0); break;
	}
	return normalize(direction);
}

float RadicalInverse(uint bits)
{
	bits = (bits << 16u) | (bits >> 16u);
	bits = ((bits & 0x55555555u) << 1u) | ((bits & 0xAAAAAAAAu) >> 1u);
	bits = ((bits & 0x33333333u) << 2u) | ((bits & 0xCCCCCCCCu) >> 2u);
	bits = ((bits & 0x0F0F0F0Fu) << 4u) | ((bits & 0xF0F0F0F0u) >> 4u);
	bits = ((bits & 0x00FF00FFu) << 8u) | ((bits & 0xFF00FF00u) >> 8u);
	return float(bits) * 2.3283064365386963e-10;
}

vec2 Hammersley(uint i, uint count)
{
	return vec2(float(i) / float(count), RadicalInverse(i));
}

mat3 TangentBasis(vec3 n)
{
	vec3 up = abs(n.y) < 0.999 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
	vec3 tangent = normalize(cross(up, n));
	vec3 bitangent = cross(n, tangent);
	return mat3(tangent, bitangent, n);
}

vec3 ImportanceSampleGgx(vec2 xi, float alpha)
{
	float phi = 2.0 * kPi * xi.x;
	float cosTheta = sqrt((1.0 - xi.y) / (1.0 + (alpha * alpha - 1.0) * xi.y));
	float sinTheta = sqrt(1.0 - cosTheta * cosTheta);
	return vec3(cos(phi) * sinTheta, sin(phi) * sinTheta, cosTheta);
}

float DistributionGgx(float nDotH, float alpha)
{
	float alpha2 = alpha * alpha;
	float denom = nDotH * nDotH * (alpha2 - 1.0) + 1.0;
	return alpha2 / (kPi * denom * denom);
}

#endif
