#include "Tension/ImGui/GameUi.h"

#include <imgui.h>

#include <algorithm>

namespace Tension
{

	namespace
	{

		ImU32 ToColor(Vector4 color)
		{
			return ImGui::ColorConvertFloat4ToU32(
				ImVec4(std::clamp(color.r, 0.0f, 1.0f), std::clamp(color.g, 0.0f, 1.0f),
					   std::clamp(color.b, 0.0f, 1.0f), std::clamp(color.a, 0.0f, 1.0f)));
		}

	} // namespace

	void DrawGameUi(ImDrawList* drawList, ImFont* font, Vector2 origin, float scale,
					const std::vector<UiCommand>& commands)
	{
		if (drawList == nullptr)
			return;

		for (const UiCommand& command : commands)
		{
			const ImVec2 position(origin.x + command.Position.x * scale, origin.y + command.Position.y * scale);
			if (command.Type == UiCommand::Kind::Rect)
			{
				const ImVec2 end(position.x + command.Size.x * scale, position.y + command.Size.y * scale);
				drawList->AddRectFilled(position, end, ToColor(command.Color));
				continue;
			}

			if (command.Text.empty() || font == nullptr)
				continue;

			const float size = command.FontSize * scale;
			const char* begin = command.Text.c_str();
			const char* end = begin + command.Text.size();
			const ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0.0f, begin, end);
			const ImVec2 aligned(position.x - extent.x * command.Align, position.y);
			// A one-pixel shadow keeps text readable over bright scenes.
			const Vector4 shadow(0.0f, 0.0f, 0.0f, command.Color.a * 0.6f);
			drawList->AddText(font, size, ImVec2(aligned.x + 1.5f * scale, aligned.y + 1.5f * scale), ToColor(shadow),
							  begin, end);
			drawList->AddText(font, size, aligned, ToColor(command.Color), begin, end);
		}
	}

} // namespace Tension
