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

	// Translate gizmo for a mesh position.
	// The editor calls PickTranslate and Translate. The hit test lives here so a viewport
	// can position a mesh without owning the axis math.
	class MeshGizmo
	{
	public:
		static constexpr float DefaultAxisLength = 1.0f;
		static constexpr float DefaultPickRadius = 0.08f;

		static std::optional<GizmoHit> PickTranslate(Vector3 position, const GizmoRay& ray, float axisLength,
													 float pickRadius);
		static Vector3 Translate(Vector3 position, GizmoAxis axis, const GizmoRay& startRay,
								 const GizmoRay& currentRay);
	};

} // namespace Tension
