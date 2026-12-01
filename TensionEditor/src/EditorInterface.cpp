#include "EditorInterface.h"

#include "EditorTheme.h"
#include "GameExport.h"

#include "Tension/Core/Log.h"
#include "Tension/ImGui/GameUi.h"
#include "Tension/ImGui/ImGuiLayer.h"
#include "Tension/ImGui/ImGuiRenderer.h"
#include "Tension/Platform/Window.h"
#include "Tension/Renderer/SceneRenderer.h"
#include "Tension/Scene/SceneDocument.h"
#include "Tension/Scene/SceneView.h"

#include <ImGuizmo.h>
#include <imgui_internal.h>
#include <imgui_stdlib.h>
#include <portable-file-dialogs.h>

#include <glm/gtx/matrix_decompose.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>

namespace Tension::Editor
{

	namespace
	{

		constexpr const char* kViewportWindow = "Viewport";
		constexpr const char* kHierarchyWindow = "Hierarchy";
		constexpr const char* kInspectorWindow = "Inspector";
		constexpr const char* kSettingsWindow = "Scene Settings";
		constexpr const char* kContentWindow = "Content";
		constexpr const char* kConsoleWindow = "Console";
		constexpr const char* kScriptWindow = "Script Editor";

		const char* const kStarterScript = R"lua(-- Spins the entity this script is attached to.
-- Docs: docs/ScriptingAPI.md. Press Play to run it.

local speed = 1.0

function OnCreate()
	print("Hello from " .. Tension.GetTag(entity))
end

function OnUpdate(dt)
	local x, y, z = Tension.GetRotation(entity)
	Tension.SetRotation(entity, x, y + speed * dt, z)
end
)lua";

		double Now()
		{
			return ImGui::GetTime();
		}

		std::string SceneTitle(const EditorSession& session)
		{
			const std::filesystem::path& path = session.GetScenePath();
			std::string title = path.empty() ? std::string("Untitled") : path.filename().string();
			if (session.IsDirty())
				title += " *";
			return title;
		}

		bool WriteTextFile(const std::filesystem::path& path, std::string_view text, std::string& error)
		{
			std::ofstream file(path, std::ios::binary);
			if (!file)
			{
				error = "Could not write " + path.generic_string();
				return false;
			}
			file.write(text.data(), static_cast<std::streamsize>(text.size()));
			return static_cast<bool>(file);
		}

		bool ReadTextFile(const std::filesystem::path& path, std::string& text)
		{
			std::ifstream file(path, std::ios::binary);
			if (!file)
				return false;
			text.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
			return true;
		}

		void PlayIcon(ImDrawList* drawList, ImVec2 center, float size, ImU32 color)
		{
			const float half = size * 0.5f;
			drawList->AddTriangleFilled(ImVec2(center.x - half * 0.6f, center.y - half),
										ImVec2(center.x - half * 0.6f, center.y + half),
										ImVec2(center.x + half * 0.9f, center.y), color);
		}

		void StopIcon(ImDrawList* drawList, ImVec2 center, float size, ImU32 color)
		{
			const float half = size * 0.42f;
			drawList->AddRectFilled(ImVec2(center.x - half, center.y - half), ImVec2(center.x + half, center.y + half),
									color, 2.0f);
		}

		void PauseIcon(ImDrawList* drawList, ImVec2 center, float size, ImU32 color)
		{
			const float half = size * 0.45f;
			const float bar = size * 0.28f;
			drawList->AddRectFilled(ImVec2(center.x - half, center.y - half),
									ImVec2(center.x - half + bar, center.y + half), color, 1.5f);
			drawList->AddRectFilled(ImVec2(center.x + half - bar, center.y - half),
									ImVec2(center.x + half, center.y + half), color, 1.5f);
		}

		void StepIcon(ImDrawList* drawList, ImVec2 center, float size, ImU32 color)
		{
			const float half = size * 0.45f;
			drawList->AddTriangleFilled(ImVec2(center.x - half, center.y - half),
										ImVec2(center.x - half, center.y + half),
										ImVec2(center.x + half * 0.4f, center.y), color);
			drawList->AddRectFilled(ImVec2(center.x + half * 0.45f, center.y - half),
									ImVec2(center.x + half, center.y + half), color, 1.0f);
		}

		// A square toolbar button with a drawn icon. Returns true when clicked.
		bool ToolButton(const char* id, void (*icon)(ImDrawList*, ImVec2, float, ImU32), ImU32 color, bool active,
						const char* tooltip, bool enabled = true)
		{
			const float size = ImGui::GetFrameHeight();
			if (!enabled)
				ImGui::BeginDisabled();
			if (active)
				ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_HeaderActive));
			const bool pressed = ImGui::Button(id, ImVec2(size * 1.3f, size));
			if (active)
				ImGui::PopStyleColor();
			const ImVec2 min = ImGui::GetItemRectMin();
			const ImVec2 max = ImGui::GetItemRectMax();
			icon(ImGui::GetWindowDrawList(), ImVec2((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f), size * 0.42f,
				 enabled ? color : IM_COL32(110, 110, 110, 255));
			if (!enabled)
				ImGui::EndDisabled();
			if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort | ImGuiHoveredFlags_AllowWhenDisabled))
				ImGui::SetTooltip("%s", tooltip);
			return pressed;
		}

		bool TextToggle(const char* label, bool active, const char* tooltip)
		{
			if (active)
				ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_HeaderActive));
			const bool pressed = ImGui::Button(label);
			if (active)
				ImGui::PopStyleColor();
			if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
				ImGui::SetTooltip("%s", tooltip);
			return pressed;
		}

	} // namespace

	EditorInterface::EditorInterface() = default;
	EditorInterface::~EditorInterface() = default;

	void EditorInterface::Initialize(const EditorServices& services, bool showStart)
	{
		m_Services = services;
		const float dpi = services.ImGui != nullptr ? services.ImGui->GetDpiScale() : 1.0f;
		ApplyEditorTheme(dpi);
		m_ContentTileSize *= dpi;
		m_ShowStart = showStart;
		LoadRecent();
		m_Initialized = true;
	}

	void EditorInterface::Status(std::string message, bool error)
	{
		if (error)
			TN_ERROR("{}", message);
		else
			TN_INFO("{}", message);
		m_StatusMessage = std::move(message);
		m_StatusError = error;
		m_StatusTime = Now();
	}

	void EditorInterface::ReportFailure(const EditorSession& session)
	{
		if (!session.GetLastError().empty())
			Status(session.GetLastError(), true);
	}

	std::filesystem::path EditorInterface::ProjectRoot(const EditorSession& session) const
	{
		if (!session.GetAssetRoot().empty())
			return session.GetAssetRoot();
		std::error_code error;
		return std::filesystem::current_path(error);
	}

	void EditorInterface::Draw(EditorSession& session, EditorServices& services)
	{
		m_Services.Renderer = services.Renderer;
		m_Services.Console = services.Console;
		m_Services.GraphicsStatus = services.GraphicsStatus;
		m_Services.AdapterName = services.AdapterName;

		const ImGuiIO& io = ImGui::GetIO();
		m_FrameTimes[m_FrameTimeIndex] = io.DeltaTime * 1000.0f;
		m_FrameTimeIndex = (m_FrameTimeIndex + 1) % static_cast<int>(std::size(m_FrameTimes));

		if (services.TargetWindow != nullptr)
			services.TargetWindow->SetTitle(SceneTitle(session) + " - Tension Editor");

		DrawDockSpace(session, services);
		if (m_ShowHierarchy)
			DrawHierarchy(session);
		if (m_ShowInspector)
			DrawInspector(session);
		if (m_ShowSettings)
			DrawSceneSettings(session);
		if (m_ShowContent)
			DrawContentBrowser(session);
		if (m_ShowConsole)
			DrawConsole(services);
		if (m_ShowScripts)
			DrawScriptEditor(session);
		DrawViewport(session, services);

		DrawStartScreen(session, services);
		DrawUnsavedPrompt(session);
		DrawExportDialog(session, services);
		DrawAbout();
		HandleShortcuts(session);
		TrackUndoGroups(session);
	}

	void EditorInterface::ResetLayout(unsigned int dockspace)
	{
		const ImGuiID root = dockspace;
		ImGui::DockBuilderRemoveNode(root);
		ImGui::DockBuilderAddNode(root, ImGuiDockNodeFlags_DockSpace);
		ImGui::DockBuilderSetNodeSize(root, ImGui::GetMainViewport()->WorkSize);

		ImGuiID center = root;
		const ImGuiID right = ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 0.24f, nullptr, &center);
		const ImGuiID left = ImGui::DockBuilderSplitNode(center, ImGuiDir_Left, 0.2f, nullptr, &center);
		const ImGuiID bottom = ImGui::DockBuilderSplitNode(center, ImGuiDir_Down, 0.3f, nullptr, &center);
		ImGuiID rightTop = right;
		const ImGuiID rightBottom = ImGui::DockBuilderSplitNode(rightTop, ImGuiDir_Down, 0.4f, nullptr, &rightTop);

		ImGui::DockBuilderDockWindow(kViewportWindow, center);
		ImGui::DockBuilderDockWindow(kHierarchyWindow, left);
		ImGui::DockBuilderDockWindow(kInspectorWindow, rightTop);
		ImGui::DockBuilderDockWindow(kSettingsWindow, rightBottom);
		ImGui::DockBuilderDockWindow(kContentWindow, bottom);
		ImGui::DockBuilderDockWindow(kConsoleWindow, bottom);
		ImGui::DockBuilderDockWindow(kScriptWindow, bottom);
		ImGui::DockBuilderFinish(root);
	}

	void EditorInterface::DrawDockSpace(EditorSession& session, EditorServices& services)
	{
		DrawMenuBar(session, services);

		ImGuiViewport* viewport = ImGui::GetMainViewport();
		const float barHeight = ImGui::GetFrameHeight() + ImGui::GetStyle().WindowPadding.y;
		const ImGuiWindowFlags barFlags =
			ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav;

		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 4.0f));
		if (ImGui::BeginViewportSideBar("##Toolbar", viewport, ImGuiDir_Up, barHeight, barFlags))
			DrawToolbar(session);
		ImGui::End();
		if (ImGui::BeginViewportSideBar("##StatusBar", viewport, ImGuiDir_Down, ImGui::GetFrameHeight(), barFlags))
			DrawStatusBar(session, services);
		ImGui::End();
		ImGui::PopStyleVar();

		const ImGuiID dockspace = ImGui::GetID("EditorDockSpace");
		if (!m_LayoutBuilt || m_ResetLayout)
		{
			// A saved layout from a previous run takes precedence unless the user asked to reset.
			if (m_ResetLayout || ImGui::DockBuilderGetNode(dockspace) == nullptr)
				ResetLayout(dockspace);
			m_LayoutBuilt = true;
			m_ResetLayout = false;
		}
		ImGui::DockSpaceOverViewport(dockspace, viewport, ImGuiDockNodeFlags_PassthruCentralNode);
	}

	void EditorInterface::DrawMenuBar(EditorSession& session, EditorServices& services)
	{
		if (!ImGui::BeginMainMenuBar())
			return;

		const bool playing = session.IsPlaying();
		if (ImGui::BeginMenu("File"))
		{
			if (ImGui::MenuItem("New Project...", nullptr, false, !playing))
				m_ShowStart = true;
			ImGui::Separator();
			if (ImGui::MenuItem("New Scene", "Ctrl+N", false, !playing))
				RequestNewScene(session);
			if (ImGui::MenuItem("Open Scene...", "Ctrl+O", false, !playing))
				BrowseOpenScene(session);
			if (ImGui::BeginMenu("Open Recent", !m_RecentScenes.empty() && !playing))
			{
				for (const std::filesystem::path& recent : m_RecentScenes)
				{
					if (ImGui::MenuItem(PathToUtf8(recent).c_str()))
						RequestOpenScene(session, recent);
				}
				ImGui::EndMenu();
			}
			ImGui::Separator();
			if (ImGui::MenuItem("Save", "Ctrl+S", false, !playing))
				Save(session, false);
			if (ImGui::MenuItem("Save As...", "Ctrl+Shift+S", false, !playing))
				Save(session, true);
			ImGui::Separator();
			if (ImGui::MenuItem("Import Assets...", nullptr, false, !playing))
				ImportAssets(session);
			if (ImGui::MenuItem("Export Game...", nullptr, false, !playing))
			{
				m_ShowExport = true;
				if (m_ExportDirectory.empty())
					m_ExportDirectory = PathToUtf8(ProjectRoot(session).parent_path() / "Build");
			}
			ImGui::Separator();
			if (ImGui::MenuItem("Exit", "Alt+F4") && RequestClose(session))
				m_ExitConfirmed = true;
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("Edit"))
		{
			if (ImGui::MenuItem("Undo", "Ctrl+Z", false, session.CanUndo() && !playing) && !session.Undo())
				ReportFailure(session);
			if (ImGui::MenuItem("Redo", "Ctrl+Y", false, session.CanRedo() && !playing) && !session.Redo())
				ReportFailure(session);
			ImGui::Separator();
			const bool selected = session.GetScene().IsAlive(session.GetSelection());
			if (ImGui::MenuItem("Duplicate", "Ctrl+D", false, selected && !playing) && !session.DuplicateSelection())
				ReportFailure(session);
			if (ImGui::MenuItem("Delete", "Del", false, selected && !playing) && !session.DestroySelection())
				ReportFailure(session);
			if (ImGui::MenuItem("Rename", "F2", false, selected && !playing))
			{
				m_RenameEntity = session.GetSelection();
				m_RenameText = session.GetScene().GetTag(m_RenameEntity);
			}
			if (ImGui::MenuItem("Frame Selection", "F", false, selected))
				session.FrameSelection();
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("Create"))
		{
			ImGui::BeginDisabled(playing);
			if (ImGui::MenuItem("Empty Entity"))
				session.CreateEntity("Entity");
			ImGui::SeparatorText("Shapes");
			if (ImGui::MenuItem("Cube"))
				session.CreateShape(PrimitiveShape::Cube);
			if (ImGui::MenuItem("Sphere"))
				session.CreateShape(PrimitiveShape::Sphere);
			if (ImGui::MenuItem("Plane"))
				session.CreateShape(PrimitiveShape::Plane);
			ImGui::SeparatorText("Lights");
			if (ImGui::MenuItem("Sun (Directional Light)"))
				session.CreateLight();
			if (ImGui::MenuItem("Point Light"))
				session.CreatePointLight();
			if (ImGui::MenuItem("Spot Light"))
				session.CreateSpotLight();
			ImGui::SeparatorText("Other");
			if (ImGui::MenuItem("Camera"))
				session.CreateCamera();
			if (ImGui::MenuItem("Prefab"))
				session.CreatePrefab("Prefab");
			ImGui::EndDisabled();
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("View"))
		{
			ImGui::MenuItem(kHierarchyWindow, nullptr, &m_ShowHierarchy);
			ImGui::MenuItem(kInspectorWindow, nullptr, &m_ShowInspector);
			ImGui::MenuItem(kSettingsWindow, nullptr, &m_ShowSettings);
			ImGui::MenuItem(kContentWindow, nullptr, &m_ShowContent);
			ImGui::MenuItem(kConsoleWindow, nullptr, &m_ShowConsole);
			ImGui::MenuItem(kScriptWindow, nullptr, &m_ShowScripts);
			ImGui::Separator();
			ImGui::MenuItem("Grid", nullptr, &m_ShowGrid);
			ImGui::MenuItem("Statistics", nullptr, &m_ShowStats);
			ImGui::Separator();
			if (ImGui::MenuItem("Reset Layout"))
				m_ResetLayout = true;
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("Play"))
		{
			if (ImGui::MenuItem(playing ? "Stop" : "Play", "Ctrl+P"))
				TogglePlay(session);
			if (ImGui::MenuItem("Pause", "Ctrl+Shift+P", session.IsPaused(), playing))
				session.SetPaused(!session.IsPaused());
			if (ImGui::MenuItem("Step One Frame", nullptr, false, playing && session.IsPaused()))
				session.StepPlay(1.0f / 60.0f);
			ImGui::Separator();
			if (ImGui::MenuItem("Reload Script Files", nullptr, false, !playing))
				Status(std::to_string(session.ReloadScriptFiles()) + " scripts reloaded");
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("Help"))
		{
			const std::filesystem::path docs = services.SamplesDirectory.empty()
												   ? std::filesystem::path()
												   : services.SamplesDirectory.parent_path() / "docs";
			if (ImGui::MenuItem("Getting Started", nullptr, false, std::filesystem::exists(docs / "GettingStarted.md")))
				OpenExternally(docs / "GettingStarted.md");
			if (ImGui::MenuItem("Scripting API", nullptr, false, std::filesystem::exists(docs / "ScriptingAPI.md")))
				OpenExternally(docs / "ScriptingAPI.md");
			if (ImGui::MenuItem("Editor Commands", nullptr, false, std::filesystem::exists(docs / "Commands.md")))
				OpenExternally(docs / "Commands.md");
			ImGui::Separator();
			if (ImGui::MenuItem("About Tension"))
				m_ShowAbout = true;
			ImGui::EndMenu();
		}

		ImGui::EndMainMenuBar();
	}

	void EditorInterface::DrawToolbar(EditorSession& session)
	{
		EditorViewport& viewport = session.GetViewport();
		const bool playing = session.IsPlaying();

		if (TextToggle("Move", viewport.GetTool() == GizmoTool::Translate, "Move tool (W)"))
			viewport.SetTool(GizmoTool::Translate);
		ImGui::SameLine(0.0f, 2.0f);
		if (TextToggle("Rotate", viewport.GetTool() == GizmoTool::Rotate, "Rotate tool (E)"))
			viewport.SetTool(GizmoTool::Rotate);
		ImGui::SameLine(0.0f, 2.0f);
		if (TextToggle("Scale", viewport.GetTool() == GizmoTool::Scale, "Scale tool (R)"))
			viewport.SetTool(GizmoTool::Scale);
		ImGui::SameLine();
		const bool local = viewport.GetSpace() == GizmoSpace::Local;
		if (TextToggle(local ? "Local" : "World", false, "Gizmo space (X)"))
			viewport.SetSpace(local ? GizmoSpace::World : GizmoSpace::Local);
		ImGui::SameLine();
		GizmoSnap& snap = viewport.GetSnap();
		if (TextToggle("Snap", snap.Enabled, "Snap while dragging (hold Ctrl to toggle)"))
			snap.Enabled = !snap.Enabled;
		ImGui::SameLine();
		ImGui::SetNextItemWidth(ImGui::GetFontSize() * 4.0f);
		if (viewport.GetTool() == GizmoTool::Rotate)
			ImGui::DragFloat("##snap", &snap.RotateDegrees, 0.5f, 1.0f, 90.0f, "%.0f deg");
		else if (viewport.GetTool() == GizmoTool::Scale)
			ImGui::DragFloat("##snap", &snap.Scale, 0.01f, 0.01f, 10.0f, "%.2f");
		else
			ImGui::DragFloat("##snap", &snap.Translate, 0.05f, 0.01f, 100.0f, "%.2f m");

		// Play controls, centered.
		const float buttonWidth = ImGui::GetFrameHeight() * 1.3f;
		const float controlsWidth = buttonWidth * 3.0f + ImGui::GetStyle().ItemSpacing.x * 2.0f;
		ImGui::SameLine((ImGui::GetWindowWidth() - controlsWidth) * 0.5f);
		if (playing)
		{
			if (ToolButton("##stop", &StopIcon, Theme::Stop, false, "Stop (Ctrl+P)"))
				TogglePlay(session);
		}
		else if (ToolButton("##play", &PlayIcon, Theme::Play, false, "Play (Ctrl+P)"))
			TogglePlay(session);
		ImGui::SameLine();
		if (ToolButton("##pause", &PauseIcon, IM_COL32(220, 220, 220, 255), session.IsPaused(), "Pause (Ctrl+Shift+P)",
					   playing))
			session.SetPaused(!session.IsPaused());
		ImGui::SameLine();
		if (ToolButton("##step", &StepIcon, IM_COL32(220, 220, 220, 255), false, "Step one frame",
					   playing && session.IsPaused()))
			session.StepPlay(1.0f / 60.0f);

		// Camera speed on the right.
		const float speedWidth = ImGui::GetFontSize() * 8.0f;
		ImGui::SameLine(ImGui::GetWindowWidth() - speedWidth - ImGui::GetStyle().WindowPadding.x);
		float speed = viewport.GetFlySpeed();
		ImGui::SetNextItemWidth(speedWidth);
		if (ImGui::SliderFloat("##speed", &speed, 0.5f, 50.0f, "Camera %.1f m/s", ImGuiSliderFlags_Logarithmic))
			viewport.SetFlySpeed(speed);
	}

	void EditorInterface::DrawStatusBar(EditorSession& session, EditorServices& services)
	{
		const bool showStatus = !m_StatusMessage.empty() && Now() - m_StatusTime < 6.0;
		if (session.IsPlaying())
		{
			ImGui::PushStyleColor(ImGuiCol_Text, session.IsPaused() ? Theme::Warning : Theme::Play);
			ImGui::TextUnformatted(session.IsPaused() ? "PAUSED" : "PLAYING");
			ImGui::PopStyleColor();
			ImGui::SameLine();
		}

		if (showStatus)
		{
			ImGui::PushStyleColor(ImGuiCol_Text, m_StatusError ? Theme::Error : ImGui::GetColorU32(ImGuiCol_Text));
			ImGui::TextUnformatted(m_StatusMessage.c_str());
			ImGui::PopStyleColor();
		}
		else
		{
			const std::string path =
				session.GetScenePath().empty() ? std::string("Unsaved scene") : PathToUtf8(session.GetScenePath());
			ImGui::TextDisabled("%s%s", path.c_str(), session.IsDirty() ? " (modified)" : "");
		}

		char right[256];
		std::snprintf(right, sizeof(right), "%zu entities   |   %.0f FPS   |   %s", session.GetScene().GetEntityCount(),
					  ImGui::GetIO().Framerate,
					  services.AdapterName.empty() ? services.GraphicsStatus.c_str() : services.AdapterName.c_str());
		const float width = ImGui::CalcTextSize(right).x;
		ImGui::SameLine(ImGui::GetWindowWidth() - width - ImGui::GetStyle().WindowPadding.x);
		ImGui::TextDisabled("%s", right);
	}

	void EditorInterface::TogglePlay(EditorSession& session)
	{
		if (session.IsPlaying())
		{
			if (!session.StopPlay())
				ReportFailure(session);
			m_GameInput = InputState{};
			return;
		}

		// Unsaved script editor changes are written first, so play runs what is on screen.
		for (ScriptDocument& document : m_Scripts)
		{
			if (document.Text == document.Saved)
				continue;
			std::string error;
			if (WriteTextFile(document.Path, document.Text, error))
				document.Saved = document.Text;
			else
				Status(error, true);
		}

		if (!session.EnterPlay())
			ReportFailure(session);
		else
			ImGui::SetWindowFocus(kViewportWindow);
	}

	void EditorInterface::HandleShortcuts(EditorSession& session)
	{
		const ImGuiIO& io = ImGui::GetIO();
		if (io.WantTextInput)
			return;

		const bool playing = session.IsPlaying();
		const bool gameHasKeys = playing && m_ViewportFocused;

		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_P) || ImGui::IsKeyPressed(ImGuiKey_F5, false))
			TogglePlay(session);
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_P))
			session.SetPaused(!session.IsPaused());
		if (gameHasKeys)
			return;

		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S))
			Save(session, false);
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_S))
			Save(session, true);
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_N))
			RequestNewScene(session);
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_O))
			BrowseOpenScene(session);
		if (playing)
			return;

		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Z) && session.CanUndo() && !session.Undo())
			ReportFailure(session);
		if ((ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Y) ||
			 ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Z)) &&
			session.CanRedo() && !session.Redo())
			ReportFailure(session);

		const bool selected = session.GetScene().IsAlive(session.GetSelection());
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_D) && selected && !session.DuplicateSelection())
			ReportFailure(session);
		if (ImGui::IsKeyPressed(ImGuiKey_Delete, false) && selected && !ImGui::IsAnyItemActive() &&
			!session.DestroySelection())
			ReportFailure(session);
		if (ImGui::IsKeyPressed(ImGuiKey_F2, false) && selected)
		{
			m_RenameEntity = session.GetSelection();
			m_RenameText = session.GetScene().GetTag(m_RenameEntity);
		}

		// Single-key tools only when no modifier is held and the camera is not flying.
		if (io.KeyCtrl || io.KeyAlt || io.KeyShift || m_Flying)
			return;
		if (ImGui::IsKeyPressed(ImGuiKey_F, false) && selected)
			session.FrameSelection();
		if (ImGui::IsKeyPressed(ImGuiKey_W, false))
			session.GetViewport().SetTool(GizmoTool::Translate);
		if (ImGui::IsKeyPressed(ImGuiKey_E, false))
			session.GetViewport().SetTool(GizmoTool::Rotate);
		if (ImGui::IsKeyPressed(ImGuiKey_R, false))
			session.GetViewport().SetTool(GizmoTool::Scale);
		if (ImGui::IsKeyPressed(ImGuiKey_X, false))
			session.GetViewport().SetSpace(session.GetViewport().GetSpace() == GizmoSpace::World ? GizmoSpace::Local
																								 : GizmoSpace::World);
	}

	void EditorInterface::TrackUndoGroups(EditorSession& session)
	{
		// Every widget interaction (a drag, a color pick, a gizmo move) becomes one undo step.
		const bool editing = ImGui::IsAnyItemActive() || m_GizmoActive;
		if (editing && !m_UndoGroupOpen && !session.IsPlaying())
		{
			session.BeginCoalesce();
			m_UndoGroupOpen = true;
		}
		else if (!editing && m_UndoGroupOpen)
		{
			session.EndCoalesce();
			m_UndoGroupOpen = false;
		}
	}

	// ------------------------------------------------------------------------------------------------
	// Viewport

	void EditorInterface::DrawViewport(EditorSession& session, EditorServices& services)
	{
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
		const bool open =
			ImGui::Begin(kViewportWindow, nullptr, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
		ImGui::PopStyleVar();
		if (!open)
		{
			m_ViewportHovered = false;
			m_ViewportFocused = false;
			ImGui::End();
			return;
		}

		const ImVec2 origin = ImGui::GetCursorScreenPos();
		const ImVec2 size = ImGui::GetContentRegionAvail();
		m_ViewportOrigin = origin;
		m_ViewportSize = size;
		m_ViewportFocused = ImGui::IsWindowFocused();

		const ImGuiIO& io = ImGui::GetIO();
		const float scaleX = io.DisplayFramebufferScale.x;
		const float scaleY = io.DisplayFramebufferScale.y;
		const auto pixelWidth = static_cast<std::uint32_t>(std::max(size.x * scaleX, 1.0f));
		const auto pixelHeight = static_cast<std::uint32_t>(std::max(size.y * scaleY, 1.0f));
		session.SetViewportSize(pixelWidth, pixelHeight);
		m_GameViewSize = Vector2(static_cast<float>(pixelWidth), static_cast<float>(pixelHeight));

		SceneRenderer* renderer = services.Renderer;
		if (renderer != nullptr && size.x >= 2.0f && size.y >= 2.0f)
		{
			std::string error;
			RenderScene scene = session.BuildRenderScene(error);
			scene.ShowGrid = scene.ShowGrid && m_ShowGrid;
			static std::string s_LastError;
			if (error != s_LastError)
			{
				s_LastError = error;
				if (!error.empty())
					TN_WARN("{}", error);
			}
			renderer->Render(scene, pixelWidth, pixelHeight);
			ImGui::Image(ImGuiRenderer::ToTextureId(renderer->GetOutput()), size);
		}
		else
		{
			ImGui::InvisibleButton("##noviewport", ImVec2(std::max(size.x, 1.0f), std::max(size.y, 1.0f)));
			const char* message = services.GraphicsStatus.empty() ? "No GPU" : services.GraphicsStatus.c_str();
			const ImVec2 textSize = ImGui::CalcTextSize(message);
			ImGui::GetWindowDrawList()->AddText(
				ImVec2(origin.x + (size.x - textSize.x) * 0.5f, origin.y + (size.y - textSize.y) * 0.5f), Theme::Error,
				message);
		}

		m_ViewportHovered = ImGui::IsItemHovered();
		HandleViewportDrop(session, origin);

		if (session.IsPlaying())
		{
			ImFont* font = services.ImGui != nullptr ? services.ImGui->GetFont(FontRole::Regular) : nullptr;
			DrawGameUi(ImGui::GetWindowDrawList(), font, Vector2(origin.x, origin.y), 1.0f / scaleX,
					   session.GetScene().GetUiCommands());
		}
		else
		{
			DrawViewportOverlays(session, origin, size);
			DrawGizmo(session, origin, size);
		}

		// Clicking selects, unless the click was on the gizmo or was the start of a camera move.
		if (m_ViewportHovered && ImGui::IsMouseReleased(ImGuiMouseButton_Left) && !io.KeyAlt && !m_GizmoActive &&
			!ImGuizmo::IsOver() && ImGui::GetMouseDragDelta(ImGuiMouseButton_Left).x == 0.0f &&
			ImGui::GetMouseDragDelta(ImGuiMouseButton_Left).y == 0.0f && !session.IsPlaying())
		{
			const ImVec2 mouse = ImGui::GetMousePos();
			session.PickAt((mouse.x - origin.x) * scaleX, (mouse.y - origin.y) * scaleY);
		}
		if (m_ViewportHovered &&
			(ImGui::IsMouseClicked(ImGuiMouseButton_Right) || ImGui::IsMouseClicked(ImGuiMouseButton_Middle)))
			ImGui::SetWindowFocus();

		UpdateViewportCamera(session, m_ViewportHovered);

		// Game input: the window's input while the game view has focus, mouse relative to the view.
		m_GameInput = InputState{};
		if (session.IsPlaying() && (m_ViewportFocused || m_ViewportHovered) && !io.WantTextInput &&
			services.TargetWindow != nullptr)
		{
			m_GameInput = services.TargetWindow->GetInput();
			const ImVec2 windowOrigin = ImGui::GetMainViewport()->Pos;
			m_GameInput.OffsetMouse(
				Vector2(-(origin.x - windowOrigin.x) * scaleX, -(origin.y - windowOrigin.y) * scaleY));
		}

		if (m_ShowStats && !session.IsPlaying())
			DrawStats(services);
		ImGui::End();
	}

	void EditorInterface::DrawStats(EditorServices& services)
	{
		if (services.Renderer == nullptr)
			return;

		const RenderStats& stats = services.Renderer->GetStats();
		float average = 0.0f;
		for (const float time : m_FrameTimes)
			average += time;
		average /= static_cast<float>(std::size(m_FrameTimes));

		const ImVec2 position(m_ViewportOrigin.x + 10.0f, m_ViewportOrigin.y + 10.0f);
		char text[256];
		std::snprintf(text, sizeof(text), "%.1f ms  (%.0f FPS)\n%u draws  %u triangles\n%u visible  %u culled", average,
					  average > 0.0f ? 1000.0f / average : 0.0f, stats.DrawCalls, stats.Triangles, stats.VisibleItems,
					  stats.CulledItems);
		const ImVec2 textSize = ImGui::CalcTextSize(text);
		ImDrawList* drawList = ImGui::GetWindowDrawList();
		drawList->AddRectFilled(ImVec2(position.x - 6.0f, position.y - 4.0f),
								ImVec2(position.x + textSize.x + 6.0f, position.y + textSize.y + 4.0f),
								IM_COL32(16, 17, 20, 170), 4.0f);
		drawList->AddText(position, IM_COL32(220, 222, 226, 255), text);
	}

	void EditorInterface::UpdateViewportCamera(EditorSession& session, bool hovered)
	{
		const ImGuiIO& io = ImGui::GetIO();
		EditorViewport& viewport = session.GetViewport();
		if (session.IsPlaying())
		{
			m_Flying = false;
			return;
		}

		// Right mouse: fly. Hold and use WASD, Q and E. The wheel changes speed while flying.
		if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
			m_Flying = true;
		if (!ImGui::IsMouseDown(ImGuiMouseButton_Right))
			m_Flying = false;

		if (m_Flying)
		{
			viewport.Look(io.MouseDelta.x, io.MouseDelta.y);
			Vector3 direction(0.0f);
			if (ImGui::IsKeyDown(ImGuiKey_W))
				direction.z += 1.0f;
			if (ImGui::IsKeyDown(ImGuiKey_S))
				direction.z -= 1.0f;
			if (ImGui::IsKeyDown(ImGuiKey_D))
				direction.x += 1.0f;
			if (ImGui::IsKeyDown(ImGuiKey_A))
				direction.x -= 1.0f;
			if (ImGui::IsKeyDown(ImGuiKey_E))
				direction.y += 1.0f;
			if (ImGui::IsKeyDown(ImGuiKey_Q))
				direction.y -= 1.0f;
			viewport.Fly(direction, io.DeltaTime, io.KeyShift);
			if (io.MouseWheel != 0.0f)
				viewport.SetFlySpeed(viewport.GetFlySpeed() * std::pow(1.2f, io.MouseWheel));
			ImGui::SetMouseCursor(ImGuiMouseCursor_None);
			return;
		}

		if (!hovered && !ImGui::IsMouseDragging(ImGuiMouseButton_Middle) &&
			!ImGui::IsMouseDragging(ImGuiMouseButton_Left))
			return;

		if (ImGui::IsMouseDown(ImGuiMouseButton_Middle))
			viewport.Pan(io.MouseDelta.x, io.MouseDelta.y);
		else if (io.KeyAlt && ImGui::IsMouseDown(ImGuiMouseButton_Left))
			viewport.Orbit(io.MouseDelta.x, io.MouseDelta.y);

		if (hovered && io.MouseWheel != 0.0f)
			viewport.Zoom(io.MouseWheel);
	}

	void EditorInterface::DrawViewportOverlays(EditorSession& session, ImVec2 origin, ImVec2 size)
	{
		const Scene& scene = session.GetScene();
		const Camera& camera = session.GetViewport().GetViewCamera();
		const ImGuiIO& io = ImGui::GetIO();
		ImDrawList* drawList = ImGui::GetWindowDrawList();
		drawList->PushClipRect(origin, ImVec2(origin.x + size.x, origin.y + size.y), true);

		const float iconSize = ImGui::GetFontSize() * 1.3f;
		for (const Entity entity : scene.GetEntities())
		{
			if (scene.IsPrefab(entity))
				continue;

			IconShape shape;
			ImU32 color;
			if (scene.HasComponent<DirectionalLightComponent>(entity))
			{
				shape = IconShape::Sun;
				color = Theme::Light;
			}
			else if (scene.HasComponent<PointLightComponent>(entity))
			{
				shape = IconShape::Bulb;
				color = Theme::Light;
			}
			else if (scene.HasComponent<SpotLightComponent>(entity))
			{
				shape = IconShape::Spot;
				color = Theme::Light;
			}
			else if (scene.HasComponent<CameraComponent>(entity))
			{
				shape = IconShape::Camera;
				color = Theme::CameraIcon;
			}
			else
				continue;

			float pixelX = 0.0f;
			float pixelY = 0.0f;
			if (!camera.WorldToScreen(scene.GetTranslation(entity), m_GameViewSize.x, m_GameViewSize.y, pixelX, pixelY))
				continue;

			const ImVec2 center(origin.x + pixelX / io.DisplayFramebufferScale.x,
								origin.y + pixelY / io.DisplayFramebufferScale.y);
			const bool selected = entity == session.GetSelection();
			drawList->AddCircleFilled(center, iconSize * 0.75f,
									  selected ? IM_COL32(255, 158, 38, 90) : IM_COL32(0, 0, 0, 90));
			DrawIcon(drawList, shape, center, iconSize, color);
		}
		drawList->PopClipRect();
	}

	void EditorInterface::DrawGizmo(EditorSession& session, ImVec2 origin, ImVec2 size)
	{
		const Entity selection = session.GetSelection();
		Scene& scene = session.GetScene();
		const bool wasActive = m_GizmoActive;
		m_GizmoActive = false;
		EditorViewport& viewport = session.GetViewport();
		const Camera& camera = viewport.GetViewCamera();

		ImGuizmo::SetOrthographic(false);
		ImGuizmo::SetDrawlist(ImGui::GetWindowDrawList());
		ImGuizmo::SetRect(origin.x, origin.y, size.x, size.y);

		// The orientation cube in the corner turns the editor camera.
		const float cubeSize = ImGui::GetFontSize() * 6.0f;
		Mat4 cubeView = camera.View();
		ImGuizmo::ViewManipulate(&cubeView[0][0], viewport.GetDistance(),
								 ImVec2(origin.x + size.x - cubeSize - 8.0f, origin.y + 8.0f),
								 ImVec2(cubeSize, cubeSize), IM_COL32(0, 0, 0, 0));
		if (cubeView != camera.View() && !viewport.HasPlayCamera())
		{
			const Mat4 inverse = glm::inverse(cubeView);
			const Vector3 eye(inverse[3]);
			const Vector3 forward = -Vector3(inverse[2]);
			viewport.LookFrom(eye, eye + forward * viewport.GetDistance());
		}

		if (!scene.IsAlive(selection) || scene.IsPrefab(selection))
			return;
		const TransformComponent* transform = scene.TryGetComponent<TransformComponent>(selection);
		if (transform == nullptr)
			return;

		Mat4 view = camera.View();
		const Mat4 projection = camera.Projection();
		Mat4 matrix = transform->GetMatrix();

		ImGuizmo::OPERATION operation = ImGuizmo::TRANSLATE;
		const GizmoSnap& snapSettings = viewport.GetSnap();
		float snap[3] = {snapSettings.Translate, snapSettings.Translate, snapSettings.Translate};
		if (viewport.GetTool() == GizmoTool::Rotate)
		{
			operation = ImGuizmo::ROTATE;
			snap[0] = snap[1] = snap[2] = snapSettings.RotateDegrees;
		}
		else if (viewport.GetTool() == GizmoTool::Scale)
		{
			operation = ImGuizmo::SCALE;
			snap[0] = snap[1] = snap[2] = snapSettings.Scale;
		}
		const ImGuizmo::MODE mode = viewport.GetSpace() == GizmoSpace::Local || operation == ImGuizmo::SCALE
										? ImGuizmo::LOCAL
										: ImGuizmo::WORLD;
		const bool snapping = snapSettings.Enabled != ImGui::GetIO().KeyCtrl;

		const bool changed = ImGuizmo::Manipulate(&view[0][0], &projection[0][0], operation, mode, &matrix[0][0],
												  nullptr, snapping ? snap : nullptr);
		m_GizmoActive = ImGuizmo::IsUsing();
		if (!wasActive && m_GizmoActive)
			TrackUndoGroups(session);

		if (changed)
		{
			Vector3 translation;
			Quaternion rotation;
			Vector3 scale;
			Vector3 skew;
			Vector4 perspective;
			if (glm::decompose(matrix, scale, rotation, translation, skew, perspective))
			{
				const Vector3 euler = glm::eulerAngles(rotation);
				if (!session.SetTransform(translation, euler, scale))
					ReportFailure(session);
				m_EulerEntity = {};
			}
		}
	}

	void EditorInterface::HandleViewportDrop(EditorSession& session, ImVec2 origin)
	{
		if (session.IsPlaying() || !ImGui::BeginDragDropTarget())
			return;

		const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(AssetPayload);
		if (payload == nullptr)
		{
			ImGui::EndDragDropTarget();
			return;
		}

		const std::filesystem::path path = PathFromUtf8(
			std::string_view(static_cast<const char*>(payload->Data), static_cast<std::size_t>(payload->DataSize)));
		const ImGuiIO& io = ImGui::GetIO();
		const ImVec2 mouse = ImGui::GetMousePos();
		const float x = (mouse.x - origin.x) * io.DisplayFramebufferScale.x;
		const float y = (mouse.y - origin.y) * io.DisplayFramebufferScale.y;

		// Where the cursor ray meets the ground plane, or a point in front of the camera.
		const ViewportRay ray = session.GetViewport().RayAt(x, y);
		Vector3 drop = ray.Origin + ray.Direction * 8.0f;
		if (std::abs(ray.Direction.y) > 1.0e-4f)
		{
			const float t = -ray.Origin.y / ray.Direction.y;
			if (t > 0.0f && t < 500.0f)
				drop = ray.Origin + ray.Direction * t;
		}

		switch (ClassifyAsset(path))
		{
			case AssetKind::Mesh:
			{
				const Entity placed = session.PlaceMesh(path);
				if (!placed)
					ReportFailure(session);
				else
					session.SetTranslation(drop);
				break;
			}
			case AssetKind::Sound:
				if (!session.PlaceSound(path))
					ReportFailure(session);
				break;
			case AssetKind::Environment:
				if (!session.SetEnvironment(PathToUtf8(path)))
					ReportFailure(session);
				break;
			case AssetKind::Script:
			case AssetKind::Image:
			{
				// Scripts and textures go onto the entity under the cursor.
				if (!session.PickAt(x, y))
				{
					Status("Drop scripts and textures onto an entity", true);
					break;
				}
				if (ClassifyAsset(path) == AssetKind::Script)
				{
					if (!session.SetScriptFile(path))
						ReportFailure(session);
				}
				else
				{
					const MaterialComponent* existing =
						session.GetScene().TryGetComponent<MaterialComponent>(session.GetSelection());
					MaterialComponent material = existing != nullptr ? *existing : MaterialComponent{};
					material.BaseColorTexture = PathToUtf8(path);
					if (!session.SetMaterial(material))
						ReportFailure(session);
				}
				break;
			}
			case AssetKind::Scene:
				RequestOpenScene(session, path);
				break;
			default:
				Status("That file type cannot be placed in the scene", true);
				break;
		}
		ImGui::EndDragDropTarget();
	}

	// ------------------------------------------------------------------------------------------------
	// Scene files

	void EditorInterface::RequestNewScene(EditorSession& session)
	{
		if (session.IsPlaying())
			return;
		m_Pending = Pending::NewScene;
		if (!session.IsDirty())
			RunPending(session);
	}

	void EditorInterface::RequestOpenScene(EditorSession& session, const std::filesystem::path& path)
	{
		if (session.IsPlaying())
			return;
		m_Pending = Pending::OpenScene;
		m_PendingPath = path;
		if (!session.IsDirty())
			RunPending(session);
	}

	void EditorInterface::BrowseOpenScene(EditorSession& session)
	{
		if (session.IsPlaying())
			return;
		const std::vector<std::string> result =
			pfd::open_file("Open Scene", ProjectRoot(session).string(), {"Tension Scene", "*.tscene"}).result();
		if (!result.empty())
			RequestOpenScene(session, std::filesystem::path(result.front()));
	}

	bool EditorInterface::RequestClose(EditorSession& session)
	{
		if (session.IsPlaying())
			session.StopPlay();
		const bool scriptsDirty = std::any_of(m_Scripts.begin(), m_Scripts.end(), [](const ScriptDocument& document)
											  { return document.Text != document.Saved; });
		if (!session.IsDirty() && !scriptsDirty)
			return true;
		m_Pending = Pending::Exit;
		return false;
	}

	void EditorInterface::Save(EditorSession& session, bool saveAs)
	{
		if (session.IsPlaying())
		{
			Status("Stop play before saving", true);
			return;
		}

		std::filesystem::path path = session.GetScenePath();
		if (saveAs || path.empty())
		{
			const std::filesystem::path start = path.empty() ? ProjectRoot(session) / "main.tscene" : path;
			const std::string chosen =
				pfd::save_file("Save Scene", start.string(), {"Tension Scene", "*.tscene"}, pfd::opt::force_overwrite)
					.result();
			if (chosen.empty())
				return;
			path = std::filesystem::path(chosen);
			if (path.extension() != ".tscene")
				path += ".tscene";
		}

		if (session.Save(path))
		{
			AddRecent(path);
			Status("Saved " + PathToUtf8(path));
		}
		else
			ReportFailure(session);
	}

	void EditorInterface::RunPending(EditorSession& session)
	{
		const Pending pending = m_Pending;
		m_Pending = Pending::None;
		switch (pending)
		{
			case Pending::NewScene:
				if (!session.NewScene())
					ReportFailure(session);
				break;
			case Pending::OpenScene:
				if (session.Load(m_PendingPath))
				{
					AddRecent(m_PendingPath);
					m_ContentDirectory.clear();
					Status("Opened " + PathToUtf8(m_PendingPath));
				}
				else
					ReportFailure(session);
				break;
			case Pending::NewProject:
				CreateProject(session, m_PendingPath);
				break;
			case Pending::Exit:
				m_ExitConfirmed = true;
				break;
			case Pending::None:
				break;
		}
	}

	void EditorInterface::CreateProject(EditorSession& session, const std::filesystem::path& directory)
	{
		std::error_code error;
		std::filesystem::create_directories(directory / "scripts", error);
		std::filesystem::create_directories(directory / "assets", error);
		if (error)
		{
			Status("Could not create the project folder: " + error.message(), true);
			return;
		}

		std::string writeError;
		const std::filesystem::path script = directory / "scripts" / "spin.lua";
		if (!std::filesystem::exists(script))
			WriteTextFile(script, kStarterScript, writeError);

		if (!session.NewScene())
		{
			ReportFailure(session);
			return;
		}
		session.SetAssetRoot(directory);

		// A small lit starter scene so a new project shows something on Play.
		session.CreateLight();
		session.SetRotationEuler(Vector3(glm::radians(-50.0f), glm::radians(-35.0f), 0.0f));
		session.CreateShape(PrimitiveShape::Plane);
		session.SetTag("Ground");
		session.SetScale(Vector3(20.0f, 1.0f, 20.0f));
		MaterialComponent ground;
		ground.Name = "Ground";
		ground.BaseColorFactor = Vector4(0.42f, 0.45f, 0.48f, 1.0f);
		ground.RoughnessFactor = 0.85f;
		session.SetMaterial(ground);
		session.CreateShape(PrimitiveShape::Cube);
		session.SetTag("Spinner");
		session.SetTranslation(Vector3(0.0f, 1.0f, 0.0f));
		MaterialComponent accent;
		accent.Name = "Accent";
		accent.BaseColorFactor = Vector4(0.9f, 0.35f, 0.18f, 1.0f);
		accent.RoughnessFactor = 0.35f;
		session.SetMaterial(accent);
		session.SetScriptFile(script);
		session.CreateCamera();
		session.SetTranslation(Vector3(0.0f, 3.0f, 7.0f));
		session.SetRotationEuler(Vector3(glm::radians(-18.0f), 0.0f, 0.0f));
		session.GetViewport().ClearSelection();

		const std::filesystem::path scene = directory / "main.tscene";
		if (session.Save(scene))
		{
			AddRecent(scene);
			m_ContentDirectory.clear();
			Status("Created project in " + PathToUtf8(directory));
		}
		else
			ReportFailure(session);
	}

	void EditorInterface::ImportAssets(EditorSession& session)
	{
		const std::vector<std::string> files =
			pfd::open_file(
				"Import Assets", "",
				{"Assets", "*.gltf *.glb *.png *.jpg *.jpeg *.hdr *.wav *.mp3 *.ogg *.flac *.lua", "All Files", "*"},
				pfd::opt::multiselect)
				.result();
		const std::filesystem::path target = m_ContentDirectory.empty() ? ProjectRoot(session) : m_ContentDirectory;
		int imported = 0;
		for (const std::string& file : files)
		{
			const std::filesystem::path source(file);
			const AssetKind kind = ClassifyAsset(source);
			if (kind == AssetKind::Mesh)
			{
				// Meshes bring their buffers and textures with them.
				if (!session.ImportMesh(source).empty())
					++imported;
				else
					ReportFailure(session);
				continue;
			}

			std::error_code error;
			std::filesystem::copy_file(source, target / source.filename(), std::filesystem::copy_options::skip_existing,
									   error);
			if (error)
				Status("Could not import " + file + ": " + error.message(), true);
			else
				++imported;
		}
		if (imported > 0)
			Status("Imported " + std::to_string(imported) + " files");
		m_ContentRefreshTime = 0.0;
	}

	void EditorInterface::OpenScript(const std::filesystem::path& path)
	{
		for (std::size_t index = 0; index < m_Scripts.size(); ++index)
		{
			if (m_Scripts[index].Path == path)
			{
				m_Scripts[index].Open = true;
				m_FocusScript = static_cast<int>(index);
				m_ShowScripts = true;
				return;
			}
		}

		ScriptDocument document;
		document.Path = path;
		if (!ReadTextFile(path, document.Text))
		{
			Status("Could not open " + PathToUtf8(path), true);
			return;
		}
		document.Saved = document.Text;
		m_Scripts.push_back(std::move(document));
		m_FocusScript = static_cast<int>(m_Scripts.size()) - 1;
		m_ShowScripts = true;
	}

	void EditorInterface::OpenAsset(EditorSession& session, const ContentEntry& entry)
	{
		switch (entry.Kind)
		{
			case AssetKind::Directory:
				m_ContentDirectory = entry.Path;
				m_ContentRefreshTime = 0.0;
				break;
			case AssetKind::Scene:
				RequestOpenScene(session, entry.Path);
				break;
			case AssetKind::Script:
				OpenScript(entry.Path);
				break;
			case AssetKind::Mesh:
				if (!session.IsPlaying() && !session.PlaceMesh(entry.Path))
					ReportFailure(session);
				break;
			case AssetKind::Environment:
				if (!session.IsPlaying() && !session.SetEnvironment(PathToUtf8(entry.Path)))
					ReportFailure(session);
				break;
			case AssetKind::Sound:
				if (!session.IsPlaying() && !session.PlaceSound(entry.Path))
					ReportFailure(session);
				break;
			default:
				OpenExternally(entry.Path);
				break;
		}
	}

	// ------------------------------------------------------------------------------------------------
	// Dialogs

	void EditorInterface::DrawUnsavedPrompt(EditorSession& session)
	{
		if (m_Pending != Pending::None && !ImGui::IsPopupOpen("Unsaved Changes"))
		{
			const bool scriptsDirty = std::any_of(m_Scripts.begin(), m_Scripts.end(), [](const ScriptDocument& document)
												  { return document.Text != document.Saved; });
			if (session.IsDirty() || (m_Pending == Pending::Exit && scriptsDirty))
				ImGui::OpenPopup("Unsaved Changes");
			else
				RunPending(session);
		}

		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		if (!ImGui::BeginPopupModal("Unsaved Changes", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
			return;

		ImGui::Text("Save changes to %s before continuing?", SceneTitle(session).c_str());
		ImGui::Spacing();
		const float width = ImGui::GetFontSize() * 7.0f;
		if (ColoredButton("Save", Theme::Accent, ImVec2(width, 0.0f)))
		{
			for (ScriptDocument& document : m_Scripts)
			{
				std::string error;
				if (document.Text != document.Saved && WriteTextFile(document.Path, document.Text, error))
					document.Saved = document.Text;
			}
			if (session.IsDirty())
				Save(session, false);
			ImGui::CloseCurrentPopup();
			if (!session.IsDirty())
				RunPending(session);
			else
				m_Pending = Pending::None;
		}
		ImGui::SameLine();
		if (ImGui::Button("Don't Save", ImVec2(width, 0.0f)))
		{
			ImGui::CloseCurrentPopup();
			for (ScriptDocument& document : m_Scripts)
				document.Saved = document.Text;
			RunPending(session);
		}
		ImGui::SameLine();
		if (ImGui::Button("Cancel", ImVec2(width, 0.0f)) || ImGui::IsKeyPressed(ImGuiKey_Escape))
		{
			m_Pending = Pending::None;
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}

	void EditorInterface::DrawStartScreen(EditorSession& session, EditorServices& services)
	{
		if (m_ShowStart && !ImGui::IsPopupOpen("Welcome to Tension"))
			ImGui::OpenPopup("Welcome to Tension");

		const ImGuiViewport* viewport = ImGui::GetMainViewport();
		ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		ImGui::SetNextWindowSize(ImVec2(ImGui::GetFontSize() * 40.0f, 0.0f), ImGuiCond_Appearing);
		if (!ImGui::BeginPopupModal("Welcome to Tension", &m_ShowStart, ImGuiWindowFlags_NoResize))
			return;

		ImGui::TextDisabled("Start a project, open a scene, or explore a sample.");
		ImGui::Spacing();
		const float buttonWidth = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
		const float buttonHeight = ImGui::GetFrameHeight() * 1.6f;
		if (ColoredButton("New Project...", Theme::Accent, ImVec2(buttonWidth, buttonHeight)))
		{
			const std::string folder = pfd::select_folder("Choose an empty folder for the new project").result();
			if (!folder.empty())
			{
				m_Pending = Pending::NewProject;
				m_PendingPath = std::filesystem::path(folder);
				m_ShowStart = false;
				ImGui::CloseCurrentPopup();
			}
		}
		ImGui::SameLine();
		if (ImGui::Button("Open Scene...", ImVec2(buttonWidth, buttonHeight)))
		{
			m_ShowStart = false;
			ImGui::CloseCurrentPopup();
			BrowseOpenScene(session);
		}

		if (!m_RecentScenes.empty())
		{
			ImGui::SeparatorText("Recent");
			for (const std::filesystem::path& recent : m_RecentScenes)
			{
				const std::string label = recent.filename().string() + "   " + PathToUtf8(recent.parent_path());
				if (ImGui::Selectable(label.c_str()))
				{
					m_ShowStart = false;
					ImGui::CloseCurrentPopup();
					RequestOpenScene(session, recent);
				}
			}
		}

		std::error_code error;
		if (!services.SamplesDirectory.empty() && std::filesystem::is_directory(services.SamplesDirectory, error))
		{
			ImGui::SeparatorText("Samples");
			for (const auto& sample : std::filesystem::directory_iterator(services.SamplesDirectory, error))
			{
				if (!sample.is_directory())
					continue;
				const std::filesystem::path scene = sample.path() / "main.tscene";
				if (!std::filesystem::exists(scene))
					continue;
				const std::string name = sample.path().filename().string();
				if (ImGui::Selectable(name.c_str()))
				{
					m_ShowStart = false;
					ImGui::CloseCurrentPopup();
					RequestOpenScene(session, scene);
				}
			}
		}

		ImGui::Spacing();
		if (ImGui::Button("Start with an empty scene", ImVec2(-FLT_MIN, 0.0f)))
		{
			m_ShowStart = false;
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}

	void EditorInterface::DrawExportDialog(EditorSession& session, EditorServices& services)
	{
		if (m_ShowExport && !ImGui::IsPopupOpen("Export Game"))
			ImGui::OpenPopup("Export Game");

		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		ImGui::SetNextWindowSize(ImVec2(ImGui::GetFontSize() * 34.0f, 0.0f), ImGuiCond_Appearing);
		if (!ImGui::BeginPopupModal("Export Game", &m_ShowExport, ImGuiWindowFlags_NoResize))
			return;

		ImGui::TextWrapped("Builds a folder with the game executable, game.cfg, and a copy of the project. "
						   "Send the whole folder to players.");
		ImGui::Spacing();
		if (BeginProperties("##export"))
		{
			TextControl("Title", m_ExportTitle);
			PropertyLabel("Output folder");
			const float browseWidth = ImGui::GetFrameHeight() * 1.5f;
			ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - browseWidth -
									ImGui::GetStyle().ItemInnerSpacing.x);
			ImGui::InputText("##output", &m_ExportDirectory);
			ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
			if (ImGui::Button("...", ImVec2(browseWidth, 0.0f)))
			{
				const std::string folder = pfd::select_folder("Export to", m_ExportDirectory).result();
				if (!folder.empty())
					m_ExportDirectory = folder;
			}
			PropertyLabel("Window size");
			ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.5f - 4.0f);
			ImGui::InputInt("##width", &m_ExportWidth, 0);
			ImGui::SameLine();
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::InputInt("##height", &m_ExportHeight, 0);
			CheckboxControl("Fullscreen", m_ExportFullscreen);
			EndProperties();
		}

		const bool runtimeFound = std::filesystem::exists(services.RuntimeExecutable);
		if (!runtimeFound)
			ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(Theme::Error),
							   "TensionRuntime was not found beside the editor.");
		ImGui::Spacing();
		ImGui::BeginDisabled(!runtimeFound || m_ExportDirectory.empty() || m_ExportTitle.empty());
		if (ColoredButton("Export", Theme::Accent, ImVec2(-FLT_MIN, ImGui::GetFrameHeight() * 1.4f)))
		{
			GameConfig config;
			config.Title = m_ExportTitle;
			config.Width = static_cast<std::uint32_t>(std::clamp(m_ExportWidth, 320, 7680));
			config.Height = static_cast<std::uint32_t>(std::clamp(m_ExportHeight, 240, 4320));
			config.Fullscreen = m_ExportFullscreen;
			const std::filesystem::path output = PathFromUtf8(m_ExportDirectory) / ExecutableName(m_ExportTitle);
			if (session.ExportRuntime(output, services.RuntimeExecutable, config))
			{
				Status("Exported to " + PathToUtf8(output));
				OpenExternally(output);
				m_ShowExport = false;
				ImGui::CloseCurrentPopup();
			}
			else
				ReportFailure(session);
		}
		ImGui::EndDisabled();
		ImGui::EndPopup();
	}

	void EditorInterface::DrawAbout()
	{
		if (m_ShowAbout && !ImGui::IsPopupOpen("About Tension"))
			ImGui::OpenPopup("About Tension");
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		if (!ImGui::BeginPopupModal("About Tension", &m_ShowAbout, ImGuiWindowFlags_AlwaysAutoResize))
			return;
		ImGui::Text("Tension Engine");
		ImGui::TextDisabled("A small 3D game engine with a Vulkan renderer, Lua scripting, and physics.");
		ImGui::Spacing();
		ImGui::TextDisabled("Dear ImGui %s, ImGuizmo, NVRHI, GLFW, glm, Lua, ReactPhysics3D, miniaudio, cgltf, stb",
							IMGUI_VERSION);
		ImGui::Spacing();
		if (ImGui::Button("Close", ImVec2(-FLT_MIN, 0.0f)))
		{
			m_ShowAbout = false;
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}

	// ------------------------------------------------------------------------------------------------
	// Recent files

	void EditorInterface::LoadRecent()
	{
		m_RecentScenes.clear();
		std::string text;
		if (m_Services.SettingsDirectory.empty() || !ReadTextFile(m_Services.SettingsDirectory / "recent.txt", text))
			return;

		std::size_t start = 0;
		while (start < text.size())
		{
			std::size_t end = text.find('\n', start);
			if (end == std::string::npos)
				end = text.size();
			std::string line = text.substr(start, end - start);
			if (!line.empty() && line.back() == '\r')
				line.pop_back();
			const std::filesystem::path path = PathFromUtf8(line);
			std::error_code error;
			if (!line.empty() && std::filesystem::is_regular_file(path, error))
				m_RecentScenes.push_back(path);
			start = end + 1;
		}
	}

	void EditorInterface::SaveRecent() const
	{
		if (m_Services.SettingsDirectory.empty())
			return;
		std::string text;
		for (const std::filesystem::path& path : m_RecentScenes)
			text += PathToUtf8(path) + "\n";
		std::string error;
		WriteTextFile(m_Services.SettingsDirectory / "recent.txt", text, error);
	}

	void EditorInterface::AddRecent(const std::filesystem::path& path)
	{
		std::error_code error;
		const std::filesystem::path absolute = std::filesystem::weakly_canonical(path, error);
		const std::filesystem::path stored = error ? path : absolute;
		m_RecentScenes.erase(std::remove(m_RecentScenes.begin(), m_RecentScenes.end(), stored), m_RecentScenes.end());
		m_RecentScenes.insert(m_RecentScenes.begin(), stored);
		if (m_RecentScenes.size() > 10)
			m_RecentScenes.resize(10);
		SaveRecent();
	}

} // namespace Tension::Editor
