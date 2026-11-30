#pragma once

#include "EditorConsole.h"
#include "EditorSession.h"

#include "Tension/Audio/AudioDevice.h"
#include "Tension/Core/Layer.h"
#include "Tension/Core/Log.h"
#include "Tension/Platform/GraphicsDevice.h"
#include "Tension/Renderer/Renderer.h"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace Tension::Editor
{

	// Runs the editor session. --scene loads a scene, --commands runs a command file, and --play
	// enters play after those commands. A windowed run draws the editor interface.
	// Headless runs do not open a window.
	class EditorLayer : public Layer
	{
	public:
		EditorLayer();
		~EditorLayer() override;

		void OnUpdate(Timestep timestep) override;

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

	private:
		static void ReceiveLog(::Tension::LogLevel level, ::Tension::LogChannel channel, std::string_view message,
							   void* user);
		static void AcquireJob(void* data);
		static void SubmitJob(void* data);
		static bool RenderViewport(void* user, std::uint32_t width, std::uint32_t height,
								   std::vector<std::uint8_t>& rgba);

		bool RunStartup();
		void EnsureDevice();
		void AbandonDevice();
		void NoteScriptError();
		void UpdateSound();

		EditorSession m_Session;
		EditorConsole m_Console;
		std::unique_ptr<GraphicsDevice> m_Device;
		std::unique_ptr<Renderer> m_Renderer;
		std::unique_ptr<class EditorInterface> m_Interface;
		std::vector<std::uint8_t>* m_RenderTarget = nullptr;
		std::uint32_t m_RenderWidth = 0;
		std::uint32_t m_RenderHeight = 0;
		bool m_RenderOk = false;
		std::string m_DeviceStatus = "Vulkan device has not been queried";
		std::string m_FrameError;
		std::string m_LoggedFrameError;
		std::string m_LoggedWorldError;
		std::string m_NotedScriptError;
		AudioDevice m_Audio;
		bool m_StartupDone = false;
		bool m_AcquireAttempted = false;
		bool m_DeviceAbandoned = false;
		bool m_SoundStarted = false;
	};

} // namespace Tension::Editor
