#pragma once

// GLM 1.0 takes radians. GLM_FORCE_DEPTH_ZERO_TO_ONE is set on the Tension target
// so every translation unit that links the engine uses zero-to-one clip space.
// Include this header instead of including glm directly.

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace Tension
{

	using Vector2 = glm::vec2;
	using Vector3 = glm::vec3;
	using Vector4 = glm::vec4;
	using Mat3 = glm::mat3;
	using Mat4 = glm::mat4;

} // namespace Tension
