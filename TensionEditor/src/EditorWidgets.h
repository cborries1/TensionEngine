#pragma once

#include "Tension/Math/Math.h"

#include <imgui.h>

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace Tension::Editor
{

	// Payload type for assets dragged out of the content browser. The data is a UTF-8 path.
	inline constexpr const char* AssetPayload = "TN_ASSET";
	// Payload type for entities dragged in the hierarchy. The data is a packed Entity.
	inline constexpr const char* EntityPayload = "TN_ENTITY";

	enum class AssetKind
	{
		Directory,
		Scene,
		Mesh,
		Script,
		Image,
		Environment,
		Sound,
		Other
	};

	// Paths cross Dear ImGui (and drag-and-drop payloads) as UTF-8 text.
	std::filesystem::path PathFromUtf8(std::string_view text);
	std::string PathToUtf8(const std::filesystem::path& path);

	AssetKind ClassifyAsset(const std::filesystem::path& path);
	ImU32 AssetColor(AssetKind kind);
	const char* AssetLabel(AssetKind kind);

	enum class IconShape
	{
		Folder,
		File,
		Cube,
		Sun,
		Bulb,
		Spot,
		Camera,
		Empty,
		Sound,
		Script
	};

	// Draws a small vector icon in a box of size at the cursor and advances the cursor.
	void Icon(IconShape shape, ImU32 color, float size);
	void DrawIcon(ImDrawList* drawList, IconShape shape, ImVec2 center, float size, ImU32 color);

	// A two-column property table. Begin returns false when the table is clipped.
	bool BeginProperties(const char* id);
	void EndProperties();
	// Starts a row and puts the label in the first column. The widget goes in the second.
	void PropertyLabel(const char* label, const char* tooltip = nullptr);

	// XYZ drag fields with colored axis buttons. Clicking an axis button resets it to resetValue.
	bool Vector3Control(const char* label, Vector3& value, float speed = 0.05f, float resetValue = 0.0f,
						const char* format = "%.3f");
	bool FloatControl(const char* label, float& value, float speed = 0.05f, float minimum = 0.0f, float maximum = 0.0f,
					  const char* format = "%.3f", const char* tooltip = nullptr);
	bool SliderControl(const char* label, float& value, float minimum, float maximum, const char* format = "%.2f",
					   const char* tooltip = nullptr);
	bool CheckboxControl(const char* label, bool& value, const char* tooltip = nullptr);
	bool ColorControl(const char* label, Vector3& value, bool hdr = false);
	bool ColorControl(const char* label, Vector4& value);
	bool TextControl(const char* label, std::string& value);
	bool ComboControl(const char* label, int& index, const char* const* items, int count);

	// An asset field: shows the path, accepts a dropped asset of the given kind, and has a
	// browse button that the caller handles. Returns the new path when one was dropped or cleared.
	std::optional<std::string> AssetControl(const char* label, const std::string& path, AssetKind kind, bool& browse);

	// A full-width button tinted with color.
	bool ColoredButton(const char* label, ImU32 color, ImVec2 size = ImVec2(0.0f, 0.0f));

	void HelpMarker(const char* text);

	// Opens a file or folder with the desktop's default application.
	void OpenExternally(const std::filesystem::path& path);

} // namespace Tension::Editor
