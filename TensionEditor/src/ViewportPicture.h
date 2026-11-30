#pragma once

#include "EditorViewport.h"

#include "Tension/Renderer/Bounds.h"
#include "Tension/Renderer/RenderWorld.h"
#include "Tension/Scene/Scene.h"

#include <cstddef>
#include <cstdint>

namespace Tension::Editor
{

	// CPU image of the editor camera. Meshes come from the render world. Entities without a mesh are boxes.
	// The gizmo for the selection is drawn in the active tool. rgba is tightly packed and top-left origin.
	class ViewportPicture
	{
	public:
		static constexpr std::uint8_t ClearR = 32;
		static constexpr std::uint8_t ClearG = 34;
		static constexpr std::uint8_t ClearB = 40;

		// Imported meshes above this triangle count are drawn as their bounds.
		// The grid, selection, and gizmo stay in the picture so the view remains usable.
		static constexpr std::size_t TriangleBudget = 2048;

		static void Draw(const EditorViewport& viewport, const Scene& scene, const RenderWorld& world,
						 std::uint8_t* rgba, std::uint32_t width, std::uint32_t height,
						 const Bounds* selection = nullptr);

		// Uses rendererImage when it is a tightly packed image of width by height.
		// The grid, selection, and gizmo are drawn over that image. A null image draws the CPU picture.
		static void Compose(const EditorViewport& viewport, const Scene& scene, const RenderWorld& world,
							std::uint8_t* rgba, std::uint32_t width, std::uint32_t height, const Bounds* selection,
							const std::uint8_t* rendererImage);

		// Draws the grid, when requested, the selection bounds, and the active gizmo on top of an existing image.
		static void DrawOverlay(const EditorViewport& viewport, const Scene& scene, std::uint8_t* rgba,
								std::uint32_t width, std::uint32_t height, bool grid,
								const Bounds* selection = nullptr);
	};

} // namespace Tension::Editor
