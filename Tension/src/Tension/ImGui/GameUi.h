#pragma once

#include "Tension/Scene/Scene.h"

#include <vector>

struct ImDrawList;
struct ImFont;

namespace Tension
{

	// Draws the text and rectangles scripts requested with Tension.DrawText and Tension.DrawRect.
	// origin is the top-left of the game view in Dear ImGui coordinates. scale converts game-view
	// pixels to Dear ImGui units (1 unless the display is scaled).
	void DrawGameUi(ImDrawList* drawList, ImFont* font, Vector2 origin, float scale,
					const std::vector<UiCommand>& commands);

} // namespace Tension
