#pragma once

#include "Tension/Math/Math.h"

namespace Tension
{

	// Perspective camera. Field of view is radians. Clip space is right-handed and zero-to-one.
	class Camera
	{
	public:
		void SetPerspective(float fovYRadians, float aspect, float nearPlane, float farPlane);
		void LookAt(Vector3 position, Vector3 target, Vector3 up);

		float FovY() const
		{
			return m_FovY;
		}
		float Aspect() const
		{
			return m_Aspect;
		}
		float NearPlane() const
		{
			return m_Near;
		}
		float FarPlane() const
		{
			return m_Far;
		}
		const Vector3& Position() const
		{
			return m_Position;
		}
		const Mat4& View() const
		{
			return m_View;
		}
		const Mat4& Projection() const
		{
			return m_Projection;
		}

		bool IsValid() const;

		// pixelX and pixelY are viewport pixels with the origin at the top left.
		// The ray starts on the near plane and points into the view.
		bool ScreenPointToRay(float pixelX, float pixelY, float width, float height, Vector3& origin,
							  Vector3& direction) const;
		bool WorldToScreen(Vector3 world, float width, float height, float& pixelX, float& pixelY) const;

	private:
		float m_FovY = 1.0f;
		float m_Aspect = 1.0f;
		float m_Near = 0.1f;
		float m_Far = 100.0f;
		Vector3 m_Position{0.0f, 0.0f, 1.0f};
		Vector3 m_Target{0.0f};
		Vector3 m_Up{0.0f, 1.0f, 0.0f};
		Mat4 m_View{1.0f};
		Mat4 m_Projection{1.0f};
	};

} // namespace Tension
