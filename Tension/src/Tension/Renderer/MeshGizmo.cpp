#include "Tension/Renderer/MeshGizmo.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Tension
{

	namespace
	{

		Vector3 AxisDirection(GizmoAxis axis)
		{
			switch (axis)
			{
				case GizmoAxis::X:
					return Vector3(1.0f, 0.0f, 0.0f);
				case GizmoAxis::Y:
					return Vector3(0.0f, 1.0f, 0.0f);
				case GizmoAxis::Z:
					return Vector3(0.0f, 0.0f, 1.0f);
			}

			return Vector3(1.0f, 0.0f, 0.0f);
		}

		float AxisParameter(Vector3 position, GizmoAxis axis, const GizmoRay& ray, bool& valid)
		{
			const Vector3 direction = SafeNormalize(ray.Direction, Vector3(0.0f));
			const Vector3 axisDirection = AxisDirection(axis);
			const float b = glm::dot(direction, axisDirection);
			const float denom = 1.0f - b * b;
			valid = std::abs(denom) > 1.0e-6f && glm::length(direction) > 0.5f;
			if (!valid)
				return 0.0f;

			const Vector3 delta = ray.Origin - position;
			const float d = glm::dot(direction, delta);
			const float e = glm::dot(axisDirection, delta);
			return (e - b * d) / denom;
		}

		std::optional<Vector3> IntersectPlane(Vector3 position, Vector3 normal, const GizmoRay& ray)
		{
			const Vector3 direction = SafeNormalize(ray.Direction, Vector3(0.0f));
			if (glm::length(direction) <= 0.5f)
				return std::nullopt;

			const float denominator = glm::dot(direction, normal);
			if (std::abs(denominator) <= 1.0e-6f)
				return std::nullopt;

			const float distance = glm::dot(position - ray.Origin, normal) / denominator;
			if (distance < 0.0f)
				return std::nullopt;

			return ray.Origin + direction * distance;
		}

		float SegmentDistance(Vector3 position, Vector3 axisEnd, const GizmoRay& ray, float& rayDistance,
							  Vector3& point)
		{
			point = Vector3(0.0f);
			rayDistance = 0.0f;
			const Vector3 direction = SafeNormalize(ray.Direction, Vector3(0.0f, 0.0f, -1.0f));
			const Vector3 segment = axisEnd - position;
			const float segmentLength2 = glm::dot(segment, segment);
			const Vector3 delta = position - ray.Origin;
			const float a = glm::dot(direction, direction);
			const float b = glm::dot(direction, segment);
			const float c = segmentLength2;
			const float d = glm::dot(direction, delta);
			const float e = glm::dot(segment, delta);
			const float denom = a * c - b * b;
			float segmentT = 0.0f;
			float rayT = 0.0f;
			if (std::abs(denom) > 1.0e-6f)
			{
				segmentT = std::clamp((b * d - a * e) / denom, 0.0f, 1.0f);
				rayT = (b * segmentT + d) / a;
			}
			else
			{
				const float segmentLength = std::sqrt(segmentLength2);
				if (segmentLength <= 1.0e-8f)
					return std::numeric_limits<float>::max();

				const Vector3 axisDirection = segment / segmentLength;
				const float projected = glm::dot(ray.Origin - position, axisDirection);
				segmentT = std::clamp(projected / segmentLength, 0.0f, 1.0f);
				rayT = glm::dot((position + segment * segmentT) - ray.Origin, direction);
			}

			if (rayT < 0.0f)
				rayT = 0.0f;

			point = position + segment * segmentT;
			const Vector3 closestOnRay = ray.Origin + direction * rayT;
			rayDistance = rayT;
			return glm::length(point - closestOnRay);
		}

	} // namespace

	std::optional<GizmoHit> MeshGizmo::PickTranslate(Vector3 position, const GizmoRay& ray, float axisLength,
													 float pickRadius)
	{
		if (axisLength <= 0.0f || pickRadius < 0.0f)
			return std::nullopt;

		std::optional<GizmoHit> best;
		float bestSeparation = pickRadius;
		const GizmoAxis axes[] = {GizmoAxis::X, GizmoAxis::Y, GizmoAxis::Z};
		for (const GizmoAxis axis : axes)
		{
			float distance = 0.0f;
			Vector3 point(0.0f);
			const float separation =
				SegmentDistance(position, position + AxisDirection(axis) * axisLength, ray, distance, point);
			if (separation > bestSeparation)
				continue;

			bestSeparation = separation;
			GizmoHit hit;
			hit.Axis = axis;
			hit.Distance = distance;
			hit.Point = point;
			best = hit;
		}

		return best;
	}

	Vector3 MeshGizmo::Translate(Vector3 position, GizmoAxis axis, const GizmoRay& startRay, const GizmoRay& currentRay)
	{
		bool startValid = false;
		bool currentValid = false;
		const float start = AxisParameter(position, axis, startRay, startValid);
		const float current = AxisParameter(position, axis, currentRay, currentValid);
		if (!startValid || !currentValid)
			return position;

		return position + AxisDirection(axis) * (current - start);
	}

	std::optional<GizmoHit> MeshGizmo::PickRotate(Vector3 position, const GizmoRay& ray, float radius, float pickRadius)
	{
		if (radius <= 0.0f || pickRadius < 0.0f)
			return std::nullopt;

		const Vector3 direction = SafeNormalize(ray.Direction, Vector3(0.0f));
		if (glm::length(direction) <= 0.5f)
			return std::nullopt;

		std::optional<GizmoHit> best;
		float bestDistance = std::numeric_limits<float>::max();
		const GizmoAxis axes[] = {GizmoAxis::X, GizmoAxis::Y, GizmoAxis::Z};
		for (const GizmoAxis axis : axes)
		{
			const std::optional<Vector3> point = IntersectPlane(position, AxisDirection(axis), ray);
			if (!point.has_value())
				continue;

			const float radial = glm::length(*point - position);
			if (std::abs(radial - radius) > pickRadius)
				continue;

			const float distance = glm::dot(*point - ray.Origin, direction);
			if (distance < 0.0f || distance >= bestDistance)
				continue;

			bestDistance = distance;
			GizmoHit hit;
			hit.Axis = axis;
			hit.Distance = distance;
			hit.Point = *point;
			best = hit;
		}

		return best;
	}

	Quaternion MeshGizmo::Rotate(Quaternion rotation, GizmoAxis axis, Vector3 position, const GizmoRay& startRay,
								 const GizmoRay& currentRay)
	{
		const Vector3 normal = AxisDirection(axis);
		const std::optional<Vector3> startPoint = IntersectPlane(position, normal, startRay);
		const std::optional<Vector3> currentPoint = IntersectPlane(position, normal, currentRay);
		if (!startPoint.has_value() || !currentPoint.has_value())
			return rotation;

		Vector3 start = *startPoint - position;
		Vector3 current = *currentPoint - position;
		start -= normal * glm::dot(start, normal);
		current -= normal * glm::dot(current, normal);
		if (glm::length(start) <= 1.0e-6f || glm::length(current) <= 1.0e-6f)
			return rotation;

		const float angle = std::atan2(glm::dot(glm::cross(start, current), normal), glm::dot(start, current));
		if (!std::isfinite(angle))
			return rotation;

		return glm::angleAxis(angle, normal) * rotation;
	}

	std::optional<GizmoHit> MeshGizmo::PickScale(Vector3 position, const GizmoRay& ray, float axisLength,
												 float pickRadius)
	{
		return PickTranslate(position, ray, axisLength, pickRadius);
	}

	Vector3 MeshGizmo::Scale(Vector3 scale, Quaternion rotation, GizmoAxis axis, Vector3 position,
							 const GizmoRay& startRay, const GizmoRay& currentRay)
	{
		const Vector3 moved = Translate(position, axis, startRay, currentRay);
		const Vector3 worldAxis = AxisDirection(axis);
		const float delta = glm::dot(moved - position, worldAxis);
		const Vector3 localAxis = SafeNormalize(glm::inverse(rotation) * worldAxis, worldAxis);
		return scale + localAxis * delta;
	}

} // namespace Tension
