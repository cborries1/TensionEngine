#pragma once

#include "Tension/Renderer/RenderWorld.h"

#include <cstddef>
#include <cstdint>

namespace Tension
{

	// Meshes above this triangle count are drawn as their bounds so the picture stays responsive.
	inline constexpr std::size_t ScenePictureTriangleBudget = 2048;

	// CPU image of a scene frame. rgba is tightly packed, 4 bytes per pixel, top-left origin.
	// This is not a GPU draw.
	void RasterizeScenePicture(const RenderWorld& world, std::uint8_t* rgba, std::uint32_t width, std::uint32_t height);

} // namespace Tension
