#pragma once

#include "Tension/Math/Math.h"

namespace Tension
{

	struct Bounds
	{
		Vector3 Min{0.0f};
		Vector3 Max{0.0f};
		bool Valid = false;

		void Expand(Vector3 point)
		{
			if (!Valid)
			{
				Min = point;
				Max = point;
				Valid = true;
				return;
			}

			Min = glm::min(Min, point);
			Max = glm::max(Max, point);
		}

		void Expand(const Bounds& other)
		{
			if (!other.Valid)
				return;

			Expand(other.Min);
			Expand(other.Max);
		}

		Vector3 Center() const
		{
			return (Min + Max) * 0.5f;
		}

		Vector3 Size() const
		{
			return Max - Min;
		}
	};

} // namespace Tension
