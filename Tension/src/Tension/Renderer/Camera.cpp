#include "Tension/Renderer/Camera.h"

#include <cmath>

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

	bool Camera::ScreenPointToRay(float pixelX, float pixelY, float width, float height, Vector3& origin,
								  Vector3& direction) const
	{
		direction = SafeNormalize(m_Target - m_Position, Vector3(0.0f, 0.0f, -1.0f));
		origin = m_Position;
		if (!IsValid() || width <= 0.0f || height <= 0.0f || !std::isfinite(pixelX) || !std::isfinite(pixelY))
			return false;

		const float ndcX = (2.0f * pixelX) / width - 1.0f;
		const float ndcY = 1.0f - (2.0f * pixelY) / height;
		const Mat4 inverse = glm::inverse(m_Projection * m_View);
		Vector4 nearPoint = inverse * Vector4(ndcX, ndcY, 0.0f, 1.0f);
		Vector4 farPoint = inverse * Vector4(ndcX, ndcY, 1.0f, 1.0f);
		if (std::abs(nearPoint.w) <= 1.0e-8f || std::abs(farPoint.w) <= 1.0e-8f)
			return false;

		nearPoint /= nearPoint.w;
		farPoint /= farPoint.w;
		origin = Vector3(nearPoint);
		direction = SafeNormalize(Vector3(farPoint) - Vector3(nearPoint), direction);
		return true;
	}

	bool Camera::WorldToScreen(Vector3 world, float width, float height, float& pixelX, float& pixelY) const
	{
		if (!IsValid() || width <= 0.0f || height <= 0.0f)
			return false;

		const Vector4 clip = m_Projection * m_View * Vector4(world, 1.0f);
		if (clip.w <= 1.0e-6f)
			return false;

		const Vector3 ndc = Vector3(clip) / clip.w;
		pixelX = (ndc.x * 0.5f + 0.5f) * width;
		pixelY = (1.0f - (ndc.y * 0.5f + 0.5f)) * height;
		return std::isfinite(pixelX) && std::isfinite(pixelY);
	}

} // namespace Tension
