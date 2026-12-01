#pragma once

#include "EditorConsole.h"
#include "EditorSession.h"
#include "EditorWidgets.h"

#include "Tension/Core/Input.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace Tension
{
	class ImGuiLayer;
	class SceneRenderer;
	class Window;
} // namespace Tension

namespace Tension::Editor
{

	// What the interface needs from the editor layer each frame.
	struct EditorServices
	{
		SceneRenderer* Renderer = nullptr;
		ImGuiLayer* ImGui = nullptr;
		Window* TargetWindow = nullptr;
		EditorConsole* Console = nullptr;
		std::string GraphicsStatus;
		std::string AdapterName;
		// Folder for recent files and the window layout.
		std::filesystem::path SettingsDirectory;
		// Folder of sample projects, empty when none ship with this build.
		std::filesystem::path SamplesDirectory;
		// TensionRuntime beside the editor, used by Export.
		std::filesystem::path RuntimeExecutable;
	};

	// The docked editor: menu bar, toolbar, viewport, hierarchy, inspector, scene settings,
	// content browser, console, and script editor. All edits go through EditorSession, so they
	// can be undone and are the same edits the command file makes.
	class EditorInterface
	{
	public:
		EditorInterface();
		~EditorInterface();

		EditorInterface(const EditorInterface&) = delete;
		EditorInterface& operator=(const EditorInterface&) = delete;

		// showStart opens the start screen (new project, open, recent, samples).
		void Initialize(const EditorServices& services, bool showStart);
		void Draw(EditorSession& session, EditorServices& services);

		// Asks to close the editor. Returns true when it may close now, or opens the
		// unsaved-changes prompt and returns false.
		bool RequestClose(EditorSession& session);
		bool IsExitConfirmed() const
		{
			return m_ExitConfirmed;
		}

		// Input for scripts during play: the window input while the game view has focus,
		// with the mouse relative to the view, or nothing.
		const InputState& GetGameInput() const
		{
			return m_GameInput;
		}
		Vector2 GetGameViewSize() const
		{
			return m_GameViewSize;
		}

	private:
		enum class Pending
		{
			None,
			NewScene,
			OpenScene,
			NewProject,
			Exit
		};

		struct ContentEntry
		{
			std::filesystem::path Path;
			std::string Name;
			AssetKind Kind = AssetKind::Other;
		};

		struct ScriptDocument
		{
			std::filesystem::path Path;
			std::string Text;
			std::string Saved;
			bool Open = true;
		};

		// Frame structure.
		void DrawDockSpace(EditorSession& session, EditorServices& services);
		void DrawMenuBar(EditorSession& session, EditorServices& services);
		void DrawToolbar(EditorSession& session);
		void DrawStatusBar(EditorSession& session, EditorServices& services);
		void HandleShortcuts(EditorSession& session);
		void TrackUndoGroups(EditorSession& session);

		// Panels.
		void DrawViewport(EditorSession& session, EditorServices& services);
		void DrawViewportOverlays(EditorSession& session, ImVec2 origin, ImVec2 size);
		void DrawGizmo(EditorSession& session, ImVec2 origin, ImVec2 size);
		void UpdateViewportCamera(EditorSession& session, bool hovered);
		void HandleViewportDrop(EditorSession& session, ImVec2 origin);
		void DrawHierarchy(EditorSession& session);
		void DrawHierarchyNode(EditorSession& session, Entity entity, const std::string& filter);
		void DrawEntityContextMenu(EditorSession& session, Entity entity);
		void DrawInspector(EditorSession& session);
		void DrawComponents(EditorSession& session, Entity entity);
		void DrawAddComponent(EditorSession& session, Entity entity);
		void DrawSceneSettings(EditorSession& session);
		void DrawContentBrowser(EditorSession& session);
		void DrawConsole(EditorServices& services);
		void DrawScriptEditor(EditorSession& session);
		void DrawStats(EditorServices& services);

		// Dialogs.
		void DrawStartScreen(EditorSession& session, EditorServices& services);
		void DrawUnsavedPrompt(EditorSession& session);
		void DrawExportDialog(EditorSession& session, EditorServices& services);
		void DrawAbout();

		// Actions.
		void RequestNewScene(EditorSession& session);
		void RequestOpenScene(EditorSession& session, const std::filesystem::path& path);
		void BrowseOpenScene(EditorSession& session);
		void Save(EditorSession& session, bool saveAs);
		void RunPending(EditorSession& session);
		void CreateProject(EditorSession& session, const std::filesystem::path& directory);
		void ImportAssets(EditorSession& session);
		void OpenAsset(EditorSession& session, const ContentEntry& entry);
		void OpenScript(const std::filesystem::path& path);
		void TogglePlay(EditorSession& session);
		void Status(std::string message, bool error = false);
		void ReportFailure(const EditorSession& session);

		std::filesystem::path ProjectRoot(const EditorSession& session) const;
		void RefreshContent(const std::filesystem::path& directory);
		void AddRecent(const std::filesystem::path& path);
		void LoadRecent();
		void SaveRecent() const;
		void ResetLayout(unsigned int dockspace);

		EditorServices m_Services;
		bool m_Initialized = false;
		bool m_LayoutBuilt = false;
		bool m_ResetLayout = false;
		bool m_ShowStart = false;
		bool m_ShowExport = false;
		bool m_ShowAbout = false;
		bool m_ShowStats = true;
		bool m_ShowGrid = true;
		bool m_ExitConfirmed = false;
		bool m_UndoGroupOpen = false;
		Pending m_Pending = Pending::None;
		std::filesystem::path m_PendingPath;

		// Panels shown.
		bool m_ShowHierarchy = true;
		bool m_ShowInspector = true;
		bool m_ShowSettings = true;
		bool m_ShowContent = true;
		bool m_ShowConsole = true;
		bool m_ShowScripts = true;

		// Viewport.
		ImVec2 m_ViewportOrigin{0.0f, 0.0f};
		ImVec2 m_ViewportSize{0.0f, 0.0f};
		bool m_ViewportHovered = false;
		bool m_ViewportFocused = false;
		bool m_Flying = false;
		bool m_GizmoActive = false;
		InputState m_GameInput;
		Vector2 m_GameViewSize{1280.0f, 720.0f};
		// Euler angles shown for the selection, kept while editing so a drag does not flip.
		Entity m_EulerEntity;
		Vector3 m_EulerDegrees{0.0f};

		// Hierarchy.
		std::string m_HierarchyFilter;
		Entity m_RenameEntity;
		std::string m_RenameText;
		Entity m_PendingDestroy;
		Entity m_ScrollTo;

		// Content browser.
		std::filesystem::path m_ContentDirectory;
		std::vector<ContentEntry> m_ContentEntries;
		double m_ContentRefreshTime = 0.0;
		std::string m_ContentFilter;
		float m_ContentTileSize = 84.0f;

		// Console.
		std::string m_ConsoleFilter;
		bool m_ConsoleShowInfo = true;
		bool m_ConsoleShowWarnings = true;
		bool m_ConsoleShowErrors = true;
		bool m_ConsoleAutoScroll = true;
		std::size_t m_ConsoleRevision = 0;

		// Script editor.
		std::vector<ScriptDocument> m_Scripts;
		int m_FocusScript = -1;

		// Export.
		std::string m_ExportTitle = "My Game";
		std::string m_ExportDirectory;
		int m_ExportWidth = 1280;
		int m_ExportHeight = 720;
		bool m_ExportFullscreen = false;

		std::vector<std::filesystem::path> m_RecentScenes;
		std::string m_StatusMessage;
		bool m_StatusError = false;
		double m_StatusTime = 0.0;
		float m_FrameTimes[120] = {};
		int m_FrameTimeIndex = 0;
	};

} // namespace Tension::Editor
