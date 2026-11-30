#pragma once

#include "Tension/Renderer/RenderWorld.h"

#include <cstdint>

namespace Tension
{

	// CPU image of a scene frame. Each instance is drawn as its bounds.
	// rgba is tightly packed, 4 bytes per pixel, top-left origin.
	// This is not a GPU draw.
	void RasterizeSceneBounds(const RenderWorld& world, std::uint8_t* rgba, std::uint32_t width, std::uint32_t height);

} // namespace Tension
