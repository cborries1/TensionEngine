#pragma once

#include "Tension/Math/Math.h"

#include <optional>

namespace Tension
{

	enum class GizmoAxis
	{
		X,
		Y,
		Z
	};

	struct GizmoRay
	{
		Vector3 Origin{0.0f};
		Vector3 Direction{0.0f, 0.0f, -1.0f};
	};

	struct GizmoHit
	{
		GizmoAxis Axis = GizmoAxis::X;
		float Distance = 0.0f;
		Vector3 Point{0.0f};
	};

	// World-axis gizmo for a mesh position.
	// Translate and scale use the axis segment. Rotate uses the circle in the plane perpendicular to the axis.
	// The hit tests live here so a viewport can edit a mesh without owning the axis math.
	class MeshGizmo
	{
	public:
		static constexpr float DefaultAxisLength = 1.0f;
		static constexpr float DefaultPickRadius = 0.08f;

		static std::optional<GizmoHit> PickTranslate(Vector3 position, const GizmoRay& ray, float axisLength,
													 float pickRadius);
		static Vector3 Translate(Vector3 position, GizmoAxis axis, const GizmoRay& startRay,
								 const GizmoRay& currentRay);

		static std::optional<GizmoHit> PickRotate(Vector3 position, const GizmoRay& ray, float radius,
												  float pickRadius);
		static Quaternion Rotate(Quaternion rotation, GizmoAxis axis, Vector3 position, const GizmoRay& startRay,
								 const GizmoRay& currentRay);

		static std::optional<GizmoHit> PickScale(Vector3 position, const GizmoRay& ray, float axisLength,
												 float pickRadius);
		// Adds the world-axis drag to scale, expressed in the entity's local axes.
		static Vector3 Scale(Vector3 scale, Quaternion rotation, GizmoAxis axis, Vector3 position,
							 const GizmoRay& startRay, const GizmoRay& currentRay);
	};

} // namespace Tension
