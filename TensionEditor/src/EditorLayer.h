#pragma once

#include "EditorCommands.h"
#include "EditorConsole.h"
#include "EditorSession.h"

#include "Tension/Audio/AudioDevice.h"
#include "Tension/Core/Layer.h"
#include "Tension/Core/Log.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

namespace Tension
{
	class GraphicsContext;
	class SceneRenderer;
} // namespace Tension

namespace Tension::Editor
{

	class EditorInterface;

	// Per-user folder for recent files and the window layout (%APPDATA%/Tension on Windows,
	// ~/Library/Application Support/Tension on macOS, ~/.config/tension on Linux).
	std::filesystem::path EditorSettingsDirectory();

	// Runs the editor. Command-line options:
	//   --scene <file>      open a scene
	//   --commands <file>   run an editor command file (see docs/Commands.md)
	//   --play              enter play after the commands
	//   --headless          no window; with --commands this is the automation mode
	// The graphical editor opens when --headless is not given.
	class EditorLayer : public Layer
	{
	public:
		EditorLayer();
		~EditorLayer() override;

		void OnUpdate(Timestep timestep) override;
		void OnImGuiRender() override;
		bool OnCloseRequested() override;

		EditorSession& GetSession()
		{
			return m_Session;
		}
		const EditorSession& GetSession() const
		{
			return m_Session;
		}
		EditorConsole& GetConsole()
		{
			return m_Console;
		}

		// Renders the session's current view to a PNG. Uses the window's GPU, or opens an offscreen
		// GPU in headless mode.
		bool Screenshot(const std::filesystem::path& path, std::uint32_t width, std::uint32_t height,
						std::string& error);

	private:
		static void ReceiveLog(::Tension::LogLevel level, ::Tension::LogChannel channel, std::string_view message,
							   void* user);

		bool RunStartup();
		bool EnsureRenderer(std::string& error);
		void UpdateAudio();
		void NoteScriptError();

		EditorSession m_Session;
		EditorConsole m_Console;
		CommandHost m_CommandHost;
		std::unique_ptr<EditorInterface> m_Interface;
		std::unique_ptr<GraphicsContext> m_OffscreenGraphics;
		std::unique_ptr<SceneRenderer> m_Renderer;
		std::string m_GraphicsStatus;
		std::string m_NotedScriptError;
		AudioDevice m_Audio;
		bool m_StartupDone = false;
		bool m_RendererFailed = false;
		bool m_WasPlaying = false;
		bool m_LoadedScene = false;
	};

} // namespace Tension::Editor
