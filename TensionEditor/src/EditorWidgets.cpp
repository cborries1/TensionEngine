#include "EditorWidgets.h"

#include "EditorTheme.h"

#include "Tension/Core/Log.h"

#include <imgui_internal.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>

namespace Tension::Editor
{

	namespace
	{

		std::string Lower(std::string text)
		{
			std::transform(text.begin(), text.end(), text.begin(),
						   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return text;
		}

		ImU32 WithAlpha(ImU32 color, float alpha)
		{
			ImVec4 value = ImGui::ColorConvertU32ToFloat4(color);
			value.w *= alpha;
			return ImGui::ColorConvertFloat4ToU32(value);
		}

	} // namespace

	std::filesystem::path PathFromUtf8(std::string_view text)
	{
		const std::u8string utf8(reinterpret_cast<const char8_t*>(text.data()), text.size());
		return std::filesystem::path(utf8);
	}

	std::string PathToUtf8(const std::filesystem::path& path)
	{
		const std::u8string utf8 = path.generic_u8string();
		return std::string(reinterpret_cast<const char*>(utf8.data()), utf8.size());
	}

	AssetKind ClassifyAsset(const std::filesystem::path& path)
	{
		std::error_code error;
		if (std::filesystem::is_directory(path, error))
			return AssetKind::Directory;

		const std::string extension = Lower(path.extension().string());
		if (extension == ".tscene")
			return AssetKind::Scene;
		if (extension == ".gltf" || extension == ".glb")
			return AssetKind::Mesh;
		if (extension == ".lua")
			return AssetKind::Script;
		if (extension == ".png" || extension == ".jpg" || extension == ".jpeg")
			return AssetKind::Image;
		if (extension == ".hdr")
			return AssetKind::Environment;
		if (extension == ".wav" || extension == ".mp3" || extension == ".ogg" || extension == ".flac")
			return AssetKind::Sound;
		return AssetKind::Other;
	}

	ImU32 AssetColor(AssetKind kind)
	{
		switch (kind)
		{
			case AssetKind::Directory:
				return Theme::Folder;
			case AssetKind::Scene:
				return Theme::SceneFile;
			case AssetKind::Mesh:
				return Theme::MeshFile;
			case AssetKind::Script:
				return Theme::ScriptFile;
			case AssetKind::Image:
			case AssetKind::Environment:
				return Theme::ImageFile;
			case AssetKind::Sound:
				return Theme::SoundFile;
			default:
				return Theme::OtherFile;
		}
	}

	const char* AssetLabel(AssetKind kind)
	{
		switch (kind)
		{
			case AssetKind::Scene:
				return "SCN";
			case AssetKind::Mesh:
				return "MESH";
			case AssetKind::Script:
				return "LUA";
			case AssetKind::Image:
				return "IMG";
			case AssetKind::Environment:
				return "HDR";
			case AssetKind::Sound:
				return "SND";
			default:
				return "FILE";
		}
	}

	void DrawIcon(ImDrawList* drawList, IconShape shape, ImVec2 center, float size, ImU32 color)
	{
		const float half = size * 0.5f;
		const float thickness = std::max(1.0f, size * 0.09f);
		switch (shape)
		{
			case IconShape::Folder:
			{
				const ImVec2 min(center.x - half, center.y - half * 0.62f);
				const ImVec2 max(center.x + half, center.y + half * 0.78f);
				drawList->AddRectFilled(ImVec2(min.x, min.y - half * 0.22f), ImVec2(min.x + size * 0.42f, min.y + 2.0f),
										color, size * 0.08f);
				drawList->AddRectFilled(min, max, color, size * 0.1f);
				break;
			}
			case IconShape::File:
			case IconShape::Script:
			case IconShape::Sound:
			{
				const ImVec2 min(center.x - half * 0.75f, center.y - half);
				const ImVec2 max(center.x + half * 0.75f, center.y + half);
				drawList->AddRectFilled(min, max, WithAlpha(color, 0.25f), size * 0.1f);
				drawList->AddRect(min, max, color, size * 0.1f, thickness);
				if (shape == IconShape::Script)
				{
					for (int line = 0; line < 3; ++line)
					{
						const float y = center.y - half * 0.4f + static_cast<float>(line) * half * 0.4f;
						drawList->AddLine(ImVec2(min.x + half * 0.3f, y),
										  ImVec2(max.x - half * (line == 1 ? 0.6f : 0.3f), y), color, thickness);
					}
				}
				else if (shape == IconShape::Sound)
				{
					drawList->AddCircleFilled(ImVec2(center.x - half * 0.15f, center.y + half * 0.35f), half * 0.25f,
											  color);
					drawList->AddLine(ImVec2(center.x + half * 0.08f, center.y + half * 0.35f),
									  ImVec2(center.x + half * 0.08f, center.y - half * 0.45f), color, thickness);
				}
				break;
			}
			case IconShape::Cube:
			{
				const float r = half * 0.85f;
				const ImVec2 top(center.x, center.y - r);
				const ImVec2 left(center.x - r * 0.87f, center.y - r * 0.5f);
				const ImVec2 right(center.x + r * 0.87f, center.y - r * 0.5f);
				const ImVec2 middle(center.x, center.y);
				const ImVec2 bottom(center.x, center.y + r);
				const ImVec2 bottomLeft(center.x - r * 0.87f, center.y + r * 0.5f);
				const ImVec2 bottomRight(center.x + r * 0.87f, center.y + r * 0.5f);
				drawList->AddQuadFilled(top, right, middle, left, WithAlpha(color, 0.9f));
				drawList->AddQuadFilled(left, middle, bottom, bottomLeft, WithAlpha(color, 0.6f));
				drawList->AddQuadFilled(middle, right, bottomRight, bottom, WithAlpha(color, 0.4f));
				break;
			}
			case IconShape::Sun:
			{
				drawList->AddCircleFilled(center, half * 0.42f, color);
				for (int ray = 0; ray < 8; ++ray)
				{
					const float angle = static_cast<float>(ray) * 3.14159265f / 4.0f;
					const ImVec2 direction(std::cos(angle), std::sin(angle));
					drawList->AddLine(
						ImVec2(center.x + direction.x * half * 0.62f, center.y + direction.y * half * 0.62f),
						ImVec2(center.x + direction.x * half * 0.95f, center.y + direction.y * half * 0.95f), color,
						thickness);
				}
				break;
			}
			case IconShape::Bulb:
			{
				drawList->AddCircleFilled(ImVec2(center.x, center.y - half * 0.15f), half * 0.55f, color);
				drawList->AddRectFilled(ImVec2(center.x - half * 0.28f, center.y + half * 0.35f),
										ImVec2(center.x + half * 0.28f, center.y + half * 0.8f), WithAlpha(color, 0.7f),
										1.0f);
				break;
			}
			case IconShape::Spot:
			{
				drawList->AddTriangleFilled(
					ImVec2(center.x, center.y - half * 0.8f), ImVec2(center.x - half * 0.8f, center.y + half * 0.7f),
					ImVec2(center.x + half * 0.8f, center.y + half * 0.7f), WithAlpha(color, 0.5f));
				drawList->AddCircleFilled(ImVec2(center.x, center.y - half * 0.7f), half * 0.3f, color);
				break;
			}
			case IconShape::Camera:
			{
				const ImVec2 min(center.x - half * 0.9f, center.y - half * 0.5f);
				const ImVec2 max(center.x + half * 0.35f, center.y + half * 0.5f);
				drawList->AddRectFilled(min, max, color, size * 0.08f);
				drawList->AddTriangleFilled(ImVec2(max.x, center.y),
											ImVec2(center.x + half * 0.95f, center.y - half * 0.45f),
											ImVec2(center.x + half * 0.95f, center.y + half * 0.45f), color);
				break;
			}
			case IconShape::Empty:
			{
				drawList->AddCircle(center, half * 0.55f, color, 0, thickness);
				break;
			}
		}
	}

	void Icon(IconShape shape, ImU32 color, float size)
	{
		const ImVec2 position = ImGui::GetCursorScreenPos();
		const float lineHeight = ImGui::GetTextLineHeight();
		const ImVec2 center(position.x + size * 0.5f, position.y + lineHeight * 0.5f);
		DrawIcon(ImGui::GetWindowDrawList(), shape, center, size, color);
		ImGui::Dummy(ImVec2(size, lineHeight));
	}

	bool BeginProperties(const char* id)
	{
		if (!ImGui::BeginTable(id, 2, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_PadOuterX))
			return false;
		ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * 7.5f);
		ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);
		return true;
	}

	void EndProperties()
	{
		ImGui::EndTable();
	}

	void PropertyLabel(const char* label, const char* tooltip)
	{
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(label);
		if (tooltip != nullptr && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
			ImGui::SetTooltip("%s", tooltip);
		ImGui::TableSetColumnIndex(1);
		ImGui::SetNextItemWidth(-FLT_MIN);
	}

	bool Vector3Control(const char* label, Vector3& value, float speed, float resetValue, const char* format)
	{
		PropertyLabel(label);
		ImGui::PushID(label);
		bool changed = false;
		const float spacing = ImGui::GetStyle().ItemInnerSpacing.x;
		const float buttonWidth = ImGui::GetFrameHeight() * 0.9f;
		const float available = ImGui::GetContentRegionAvail().x;
		const float fieldWidth = std::max((available - (buttonWidth + spacing) * 3.0f) / 3.0f, 20.0f);
		const char* axes[3] = {"X", "Y", "Z"};
		const ImU32 colors[3] = {Theme::AxisX, Theme::AxisY, Theme::AxisZ};

		for (int axis = 0; axis < 3; ++axis)
		{
			if (axis > 0)
				ImGui::SameLine(0.0f, spacing);
			ImGui::PushStyleColor(ImGuiCol_Button, colors[axis]);
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered, WithAlpha(colors[axis], 0.85f));
			ImGui::PushStyleColor(ImGuiCol_ButtonActive, colors[axis]);
			if (ImGui::Button(axes[axis], ImVec2(buttonWidth, 0.0f)))
			{
				value[axis] = resetValue;
				changed = true;
			}
			ImGui::PopStyleColor(3);
			if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
				ImGui::SetTooltip("Reset %s", axes[axis]);
			ImGui::SameLine(0.0f, 2.0f);
			ImGui::SetNextItemWidth(fieldWidth);
			ImGui::PushID(axis);
			changed = ImGui::DragFloat("##value", &value[axis], speed, 0.0f, 0.0f, format) || changed;
			ImGui::PopID();
		}
		ImGui::PopID();
		return changed;
	}

	bool FloatControl(const char* label, float& value, float speed, float minimum, float maximum, const char* format,
					  const char* tooltip)
	{
		PropertyLabel(label, tooltip);
		ImGui::PushID(label);
		const bool changed = ImGui::DragFloat("##value", &value, speed, minimum, maximum, format,
											  minimum < maximum ? ImGuiSliderFlags_AlwaysClamp : ImGuiSliderFlags_None);
		ImGui::PopID();
		return changed;
	}

	bool SliderControl(const char* label, float& value, float minimum, float maximum, const char* format,
					   const char* tooltip)
	{
		PropertyLabel(label, tooltip);
		ImGui::PushID(label);
		const bool changed = ImGui::SliderFloat("##value", &value, minimum, maximum, format);
		ImGui::PopID();
		return changed;
	}

	bool CheckboxControl(const char* label, bool& value, const char* tooltip)
	{
		PropertyLabel(label, tooltip);
		ImGui::PushID(label);
		const bool changed = ImGui::Checkbox("##value", &value);
		ImGui::PopID();
		return changed;
	}

	bool ColorControl(const char* label, Vector3& value, bool hdr)
	{
		PropertyLabel(label);
		ImGui::PushID(label);
		ImGuiColorEditFlags flags = ImGuiColorEditFlags_Float;
		if (hdr)
			flags |= ImGuiColorEditFlags_HDR;
		const bool changed = ImGui::ColorEdit3("##value", &value.x, flags);
		ImGui::PopID();
		return changed;
	}

	bool ColorControl(const char* label, Vector4& value)
	{
		PropertyLabel(label);
		ImGui::PushID(label);
		const bool changed =
			ImGui::ColorEdit4("##value", &value.x, ImGuiColorEditFlags_Float | ImGuiColorEditFlags_AlphaBar);
		ImGui::PopID();
		return changed;
	}

	bool TextControl(const char* label, std::string& value)
	{
		PropertyLabel(label);
		ImGui::PushID(label);
		const bool changed = ImGui::InputText("##value", &value, ImGuiInputTextFlags_EnterReturnsTrue);
		ImGui::PopID();
		return changed;
	}

	bool ComboControl(const char* label, int& index, const char* const* items, int count)
	{
		PropertyLabel(label);
		ImGui::PushID(label);
		const bool changed = ImGui::Combo("##value", &index, items, count);
		ImGui::PopID();
		return changed;
	}

	std::optional<std::string> AssetControl(const char* label, const std::string& path, AssetKind kind, bool& browse)
	{
		PropertyLabel(label);
		ImGui::PushID(label);
		std::optional<std::string> result;
		const float buttonWidth = ImGui::GetFrameHeight();
		const float spacing = ImGui::GetStyle().ItemInnerSpacing.x;
		const float width = ImGui::GetContentRegionAvail().x - (buttonWidth + spacing) * (path.empty() ? 1.0f : 2.0f);

		const std::string shown = path.empty() ? std::string("None (drop ") + AssetLabel(kind) + " here)" : path;
		ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
		ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0.0f, 0.5f));
		ImGui::Button(shown.c_str(), ImVec2(std::max(width, 40.0f), 0.0f));
		ImGui::PopStyleVar();
		ImGui::PopStyleColor();
		if (!path.empty() && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
			ImGui::SetTooltip("%s", path.c_str());
		if (ImGui::BeginDragDropTarget())
		{
			if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(AssetPayload))
			{
				const std::string dropped(static_cast<const char*>(payload->Data),
										  static_cast<std::size_t>(payload->DataSize));
				if (ClassifyAsset(PathFromUtf8(dropped)) == kind)
					result = dropped;
			}
			ImGui::EndDragDropTarget();
		}

		ImGui::SameLine(0.0f, spacing);
		browse = ImGui::Button("...", ImVec2(buttonWidth, 0.0f));
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
			ImGui::SetTooltip("Browse");
		if (!path.empty())
		{
			ImGui::SameLine(0.0f, spacing);
			if (ImGui::Button("x", ImVec2(buttonWidth, 0.0f)))
				result = std::string();
			if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
				ImGui::SetTooltip("Clear");
		}
		ImGui::PopID();
		return result;
	}

	bool ColoredButton(const char* label, ImU32 color, ImVec2 size)
	{
		ImGui::PushStyleColor(ImGuiCol_Button, WithAlpha(color, 0.75f));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, color);
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, WithAlpha(color, 0.9f));
		const bool pressed = ImGui::Button(label, size);
		ImGui::PopStyleColor(3);
		return pressed;
	}

	void HelpMarker(const char* text)
	{
		ImGui::TextDisabled("(?)");
		if (ImGui::BeginItemTooltip())
		{
			ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30.0f);
			ImGui::TextUnformatted(text);
			ImGui::PopTextWrapPos();
			ImGui::EndTooltip();
		}
	}

	void OpenExternally(const std::filesystem::path& path)
	{
		const std::string text = path.string();
		if (text.find('"') != std::string::npos)
			return;
#if defined(_WIN32)
		const std::string command = "start \"\" \"" + text + "\"";
#elif defined(__APPLE__)
		const std::string command = "open \"" + text + "\" &";
#else
		const std::string command = "xdg-open \"" + text + "\" >/dev/null 2>&1 &";
#endif
		const int result = std::system(command.c_str());
		if (result != 0)
			TN_WARN("Could not open {}", text);
	}

} // namespace Tension::Editor
