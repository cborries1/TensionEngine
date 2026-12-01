#pragma once

#include <imgui.h>

namespace Tension::Editor
{

	// Colors used by editor widgets outside the Dear ImGui style.
	namespace Theme
	{
		inline constexpr ImU32 Accent = IM_COL32(66, 150, 250, 255);
		inline constexpr ImU32 AccentDim = IM_COL32(52, 112, 186, 255);
		inline constexpr ImU32 AxisX = IM_COL32(222, 72, 72, 255);
		inline constexpr ImU32 AxisY = IM_COL32(120, 196, 70, 255);
		inline constexpr ImU32 AxisZ = IM_COL32(64, 128, 236, 255);
		inline constexpr ImU32 Play = IM_COL32(88, 200, 120, 255);
		inline constexpr ImU32 Stop = IM_COL32(232, 88, 80, 255);
		inline constexpr ImU32 Warning = IM_COL32(236, 186, 70, 255);
		inline constexpr ImU32 Error = IM_COL32(238, 92, 86, 255);
		inline constexpr ImU32 TextMuted = IM_COL32(150, 154, 162, 255);
		inline constexpr ImU32 Selection = IM_COL32(255, 158, 38, 255);

		// Icon tints for asset and entity kinds.
		inline constexpr ImU32 Folder = IM_COL32(222, 178, 92, 255);
		inline constexpr ImU32 SceneFile = IM_COL32(110, 170, 255, 255);
		inline constexpr ImU32 MeshFile = IM_COL32(150, 120, 236, 255);
		inline constexpr ImU32 ScriptFile = IM_COL32(110, 200, 140, 255);
		inline constexpr ImU32 ImageFile = IM_COL32(236, 128, 170, 255);
		inline constexpr ImU32 SoundFile = IM_COL32(236, 160, 90, 255);
		inline constexpr ImU32 OtherFile = IM_COL32(140, 144, 152, 255);
		inline constexpr ImU32 Light = IM_COL32(255, 214, 102, 255);
		inline constexpr ImU32 CameraIcon = IM_COL32(150, 200, 255, 255);
	} // namespace Theme

	// Dark theme with rounded controls and a blue accent. dpiScale multiplies sizes.
	void ApplyEditorTheme(float dpiScale);

} // namespace Tension::Editor
