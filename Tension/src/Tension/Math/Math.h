#pragma once

// GLM 1.0 takes radians. GLM_FORCE_DEPTH_ZERO_TO_ONE is set on the Tension target
// so every translation unit that links the engine uses zero-to-one clip space.
// Include this header instead of including glm directly.

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

namespace Tension
{

	using Vector2 = glm::vec2;
	using Vector3 = glm::vec3;
	using Vector4 = glm::vec4;
	using Quaternion = glm::quat;
	using Mat3 = glm::mat3;
	using Mat4 = glm::mat4;

	inline constexpr float Pi = 3.14159265358979323846f;
	inline constexpr float TwoPi = Pi * 2.0f;

	// Returns fallback when value has no direction. Callers use this for lights,
	// rays, and normals that the asset or the user can leave at zero.
	inline Vector3 SafeNormalize(Vector3 value, Vector3 fallback)
	{
		const float length = glm::length(value);
		if (length <= 1.0e-6f)
			return fallback;

		return value / length;
	}

} // namespace Tension
