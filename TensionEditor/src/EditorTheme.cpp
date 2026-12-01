#include "EditorTheme.h"

namespace Tension::Editor
{

	namespace
	{

		ImVec4 Rgb(int red, int green, int blue, float alpha = 1.0f)
		{
			return ImVec4(static_cast<float>(red) / 255.0f, static_cast<float>(green) / 255.0f,
						  static_cast<float>(blue) / 255.0f, alpha);
		}

	} // namespace

	void ApplyEditorTheme(float dpiScale)
	{
		ImGuiStyle style;
		ImGui::StyleColorsDark(&style);

		style.WindowPadding = ImVec2(10.0f, 10.0f);
		style.FramePadding = ImVec2(8.0f, 5.0f);
		style.CellPadding = ImVec2(6.0f, 4.0f);
		style.ItemSpacing = ImVec2(8.0f, 6.0f);
		style.ItemInnerSpacing = ImVec2(6.0f, 4.0f);
		style.IndentSpacing = 16.0f;
		style.ScrollbarSize = 12.0f;
		style.GrabMinSize = 6.0f;
		style.WindowBorderSize = 1.0f;
		style.ChildBorderSize = 1.0f;
		style.PopupBorderSize = 1.0f;
		style.FrameBorderSize = 0.0f;
		style.TabBorderSize = 0.0f;
		style.WindowRounding = 6.0f;
		style.ChildRounding = 4.0f;
		style.FrameRounding = 4.0f;
		style.PopupRounding = 6.0f;
		style.ScrollbarRounding = 6.0f;
		style.GrabRounding = 4.0f;
		style.TabRounding = 4.0f;
		style.WindowTitleAlign = ImVec2(0.0f, 0.5f);
		style.WindowMenuButtonPosition = ImGuiDir_None;
		style.SeparatorTextBorderSize = 1.0f;
		style.DockingSeparatorSize = 2.0f;

		ImVec4* colors = style.Colors;
		const ImVec4 background = Rgb(24, 25, 28);
		const ImVec4 panel = Rgb(32, 33, 37);
		const ImVec4 frame = Rgb(44, 46, 52);
		const ImVec4 frameHover = Rgb(54, 57, 64);
		const ImVec4 frameActive = Rgb(62, 66, 74);
		const ImVec4 accent = Rgb(66, 150, 250);
		const ImVec4 accentSoft = Rgb(66, 150, 250, 0.35f);
		const ImVec4 border = Rgb(14, 15, 17);

		colors[ImGuiCol_Text] = Rgb(222, 224, 228);
		colors[ImGuiCol_TextDisabled] = Rgb(122, 126, 134);
		colors[ImGuiCol_WindowBg] = panel;
		colors[ImGuiCol_ChildBg] = Rgb(28, 29, 33);
		colors[ImGuiCol_PopupBg] = Rgb(36, 38, 43, 0.98f);
		colors[ImGuiCol_Border] = border;
		colors[ImGuiCol_BorderShadow] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
		colors[ImGuiCol_FrameBg] = frame;
		colors[ImGuiCol_FrameBgHovered] = frameHover;
		colors[ImGuiCol_FrameBgActive] = frameActive;
		colors[ImGuiCol_TitleBg] = background;
		colors[ImGuiCol_TitleBgActive] = background;
		colors[ImGuiCol_TitleBgCollapsed] = background;
		colors[ImGuiCol_MenuBarBg] = background;
		colors[ImGuiCol_ScrollbarBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
		colors[ImGuiCol_ScrollbarGrab] = Rgb(64, 67, 74);
		colors[ImGuiCol_ScrollbarGrabHovered] = Rgb(80, 84, 92);
		colors[ImGuiCol_ScrollbarGrabActive] = Rgb(96, 100, 110);
		colors[ImGuiCol_CheckMark] = accent;
		colors[ImGuiCol_SliderGrab] = Rgb(74, 80, 92);
		colors[ImGuiCol_SliderGrabActive] = accent;
		colors[ImGuiCol_Button] = frame;
		colors[ImGuiCol_ButtonHovered] = frameHover;
		colors[ImGuiCol_ButtonActive] = frameActive;
		colors[ImGuiCol_Header] = Rgb(46, 49, 56);
		colors[ImGuiCol_HeaderHovered] = Rgb(56, 60, 68);
		colors[ImGuiCol_HeaderActive] = accentSoft;
		colors[ImGuiCol_Separator] = border;
		colors[ImGuiCol_SeparatorHovered] = accentSoft;
		colors[ImGuiCol_SeparatorActive] = accent;
		colors[ImGuiCol_ResizeGrip] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
		colors[ImGuiCol_ResizeGripHovered] = accentSoft;
		colors[ImGuiCol_ResizeGripActive] = accent;
		colors[ImGuiCol_Tab] = background;
		colors[ImGuiCol_TabHovered] = Rgb(48, 51, 58);
		colors[ImGuiCol_TabSelected] = panel;
		colors[ImGuiCol_TabSelectedOverline] = accent;
		colors[ImGuiCol_TabDimmed] = background;
		colors[ImGuiCol_TabDimmedSelected] = panel;
		colors[ImGuiCol_TabDimmedSelectedOverline] = Rgb(80, 84, 92);
		colors[ImGuiCol_DockingPreview] = accentSoft;
		colors[ImGuiCol_DockingEmptyBg] = background;
		colors[ImGuiCol_PlotLines] = accent;
		colors[ImGuiCol_PlotHistogram] = accent;
		colors[ImGuiCol_TableHeaderBg] = Rgb(38, 40, 45);
		colors[ImGuiCol_TableBorderStrong] = border;
		colors[ImGuiCol_TableBorderLight] = Rgb(40, 42, 47);
		colors[ImGuiCol_TableRowBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
		colors[ImGuiCol_TableRowBgAlt] = Rgb(255, 255, 255, 0.02f);
		colors[ImGuiCol_TextSelectedBg] = accentSoft;
		colors[ImGuiCol_DragDropTarget] = accent;
		colors[ImGuiCol_NavCursor] = accent;
		colors[ImGuiCol_ModalWindowDimBg] = Rgb(0, 0, 0, 0.55f);

		style.ScaleAllSizes(dpiScale);
		style.FontScaleDpi = dpiScale;
		ImGui::GetStyle() = style;
	}

} // namespace Tension::Editor
