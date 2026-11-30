#include "Tension/Renderer/Camera.h"

namespace Tension
{

	void Camera::SetPerspective(float fovYRadians, float aspect, float nearPlane, float farPlane)
	{
		m_FovY = fovYRadians;
		m_Aspect = aspect;
		m_Near = nearPlane;
		m_Far = farPlane;
		if (IsValid())
			m_Projection = glm::perspective(m_FovY, m_Aspect, m_Near, m_Far);
	}

	void Camera::LookAt(Vector3 position, Vector3 target, Vector3 up)
	{
		m_Position = position;
		m_Target = target;
		m_Up = up;
		if (glm::length(target - position) > 1.0e-6f && glm::length(up) > 1.0e-6f)
			m_View = glm::lookAt(position, target, up);
	}

	bool Camera::IsValid() const
	{
		return m_FovY > 0.0f && m_FovY < Pi && m_Aspect > 0.0f && m_Near > 0.0f && m_Far > m_Near &&
			   glm::length(m_Target - m_Position) > 1.0e-6f && glm::length(m_Up) > 1.0e-6f;
	}

} // namespace Tension
