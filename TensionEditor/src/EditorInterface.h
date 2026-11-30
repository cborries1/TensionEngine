#pragma once

#include "EditorConsole.h"
#include "EditorSession.h"
#include "GuiDrawList.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace Tension
{
	class Window;
}

namespace Tension::Editor
{

	enum class AssetKind
	{
		Directory,
		Scene,
		Mesh,
		Script,
		Environment,
		Sound,
		File
	};

	// Fills rgba with a tightly packed, top-left RGBA image of the viewport.
	// Returns true when the engine renderer submitted that frame. A false return uses the CPU picture.
	using ViewportRenderer = bool (*)(void* user, std::uint32_t width, std::uint32_t height,
									  std::vector<std::uint8_t>& rgba);

	// Docked editor: toolbar, hierarchy, viewport, inspector, asset browser, and console.
	// Draw is one frame of panels and is usable without a window. DrawFrame also reads the window,
	// rasterizes the panels, and presents them.
	// When renderer returns a frame, the viewport shows that image. Otherwise it shows the CPU picture.
	class EditorInterface
	{
	public:
		EditorInterface();
		~EditorInterface();

		EditorInterface(const EditorInterface&) = delete;
		EditorInterface& operator=(const EditorInterface&) = delete;

		void Draw(EditorSession& session, std::string_view deviceStatus, EditorConsole* console = nullptr,
				  ViewportRenderer renderer = nullptr, void* rendererUser = nullptr);
		void DrawFrame(EditorSession& session, Window& window, std::string_view deviceStatus,
					   EditorConsole* console = nullptr, ViewportRenderer renderer = nullptr,
					   void* rendererUser = nullptr);

	private:
		enum class FilePrompt
		{
			None,
			ConfirmNew,
			OpenScene,
			SaveScene,
			ExportGame,
			ImportMesh,
			ImportEnvironment,
			ImportSound
		};

		// Text the inspector keeps while that widget is being edited.
		// A field refreshes from the scene when the selection changes or the widget is idle.
		struct EditedField
		{
			std::string Value;
			bool Active = false;
			bool WasActive = false;
			bool Drawn = false;
		};

		struct BrowserEntry
		{
			std::string Name;
			AssetKind Kind = AssetKind::File;
		};

		void DrawDock(EditorSession& session);
		void DrawToolbar(EditorSession& session);
		void DrawHierarchy(EditorSession& session);
		void DrawHierarchyNode(EditorSession& session, Entity entity);
		void DrawViewport(EditorSession& session);
		void DrawInspector(EditorSession& session);
		void DrawAssetBrowser(EditorSession& session);
		void DrawConsole();
		void DrawStatus(EditorSession& session, std::string_view deviceStatus);
		void DrawPrompt(EditorSession& session);
		void DrawMenus(EditorSession& session);
		void RefreshAssets(const std::filesystem::path& directory);
		void OpenAsset(EditorSession& session, const std::filesystem::path& path);
		void ApplyShortcuts(EditorSession& session);
		void SyncFields(const EditorSession& session);
		void BeginFields();
		void EndFields();
		void Note(EditedField& field);
		void ApplyAsset(EditorSession& session, const std::filesystem::path& path, bool place);
		void OpenPrompt(FilePrompt prompt, const EditorSession& session);
		void SetBrowser(const std::filesystem::path& directory);
		void RequestNew(EditorSession& session);
		void RequestSave(EditorSession& session);

		FilePrompt m_Prompt = FilePrompt::None;
		std::filesystem::path m_BrowserDirectory;
		std::vector<BrowserEntry> m_BrowserEntries;
		std::string m_FileName;
		std::string m_RuntimePath;
		std::string m_PromptError;
		Entity m_FieldEntity{};
		EditedField m_Tag;
		EditedField m_MeshPath;
		EditedField m_ScriptName;
		EditedField m_Script;
		std::string m_AssetFilter;
		bool m_Dragging = false;
		bool m_DockBuilt = false;
		bool m_RendererPicture = false;
		ViewportRenderer m_Renderer = nullptr;
		void* m_RendererUser = nullptr;
		EditorConsole* m_Console = nullptr;
		std::filesystem::path m_AssetRoot;
		std::filesystem::path m_AssetDirectory;
		std::vector<BrowserEntry> m_AssetEntries;
		std::string m_AssetSelection;
		std::string m_AssetMessage;
		std::filesystem::path m_PendingOpen;
		std::vector<std::uint8_t> m_Picture;
		GuiTexture m_PictureTexture{};
		std::vector<std::uint8_t> m_FontPixels;
		GuiTexture m_FontTexture{};
		std::vector<std::uint8_t> m_Frame;
		bool m_PresentFailed = false;
		void* m_Context = nullptr;
	};

} // namespace Tension::Editor
