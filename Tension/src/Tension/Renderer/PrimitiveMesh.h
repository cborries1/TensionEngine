#pragma once

#include "Tension/Renderer/Mesh.h"
#include "Tension/Scene/Components.h"

namespace Tension
{

	// Builds a mesh for an authored primitive. The result is centered on the origin.
	// A non-positive size component is treated as a very small positive extent.
	Mesh CreatePrimitiveMesh(const PrimitiveComponent& primitive);

} // namespace Tension
