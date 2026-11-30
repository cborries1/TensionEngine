#pragma once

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

	// Immediate-mode panels for the editor window: hierarchy, viewport, inspector, and scene commands.
	// Draw is one frame of panels and is usable without a window. DrawFrame also reads the window,
	// rasterizes the panels, and presents them.
	class EditorInterface
	{
	public:
		EditorInterface();
		~EditorInterface();

		EditorInterface(const EditorInterface&) = delete;
		EditorInterface& operator=(const EditorInterface&) = delete;

		void Draw(EditorSession& session, std::string_view deviceStatus);
		void DrawFrame(EditorSession& session, Window& window, std::string_view deviceStatus);

	private:
		enum class FilePrompt
		{
			None,
			ConfirmNew,
			OpenScene,
			SaveScene,
			ExportGame
		};

		struct BrowserEntry
		{
			std::string Name;
			bool Directory = false;
		};

		void DrawHierarchy(EditorSession& session);
		void DrawViewport(EditorSession& session);
		void DrawInspector(EditorSession& session);
		void DrawStatus(EditorSession& session, std::string_view deviceStatus);
		void DrawPrompt(EditorSession& session);
		void DrawMenus(EditorSession& session);
		void ApplyShortcuts(EditorSession& session);
		void SyncFields(const EditorSession& session);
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
		std::string m_Tag;
		std::string m_MeshPath;
		std::string m_ScriptName;
		std::string m_Script;
		bool m_Dragging = false;
		std::vector<std::uint8_t> m_Picture;
		GuiTexture m_PictureTexture{};
		std::vector<std::uint8_t> m_FontPixels;
		GuiTexture m_FontTexture{};
		std::vector<std::uint8_t> m_Frame;
		bool m_PresentFailed = false;
		void* m_Context = nullptr;
	};

} // namespace Tension::Editor
