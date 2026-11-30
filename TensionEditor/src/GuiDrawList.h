#pragma once

#include <cstdint>
#include <vector>

namespace Tension::Editor
{

	// One CPU texture sampled by a gui draw command. A null texture samples as white.
	struct GuiTexture
	{
		const std::uint8_t* Rgba = nullptr;
		std::uint32_t Width = 0;
		std::uint32_t Height = 0;
	};

	struct GuiVertex
	{
		float X = 0.0f;
		float Y = 0.0f;
		float U = 0.0f;
		float V = 0.0f;
		std::uint8_t R = 255;
		std::uint8_t G = 255;
		std::uint8_t B = 255;
		std::uint8_t A = 255;
	};

	// Clip bounds are framebuffer pixels. Indices address Vertices, plus VertexOffset.
	struct GuiCommand
	{
		float ClipMinX = 0.0f;
		float ClipMinY = 0.0f;
		float ClipMaxX = 0.0f;
		float ClipMaxY = 0.0f;
		const GuiTexture* Texture = nullptr;
		std::uint32_t IndexOffset = 0;
		std::uint32_t IndexCount = 0;
		std::uint32_t VertexOffset = 0;
	};

	struct GuiDrawList
	{
		std::vector<GuiVertex> Vertices;
		std::vector<std::uint32_t> Indices;
		std::vector<GuiCommand> Commands;
	};

	// Draws straight-alpha triangles over the existing buffer. The buffer is not cleared.
	void RasterizeGuiDrawList(const GuiDrawList& list, std::uint8_t* rgba, std::uint32_t width, std::uint32_t height);

} // namespace Tension::Editor
