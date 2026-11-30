#pragma once

#include "EditorConsole.h"
#include "EditorSession.h"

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

		bool RunStartup();
		void EnsureDevice();
		void SubmitViewport();
		void AbandonDevice();
		void NoteScriptError();

		EditorSession m_Session;
		EditorConsole m_Console;
		std::unique_ptr<GraphicsDevice> m_Device;
		std::unique_ptr<Renderer> m_Renderer;
		std::unique_ptr<class EditorInterface> m_Interface;
		std::vector<std::uint8_t> m_Presented;
		std::uint32_t m_PresentedWidth = 0;
		std::uint32_t m_PresentedHeight = 0;
		bool m_PresentedValid = false;
		std::string m_DeviceStatus = "Vulkan device has not been queried";
		std::string m_FrameError;
		std::string m_NotedScriptError;
		bool m_StartupDone = false;
		bool m_AcquireAttempted = false;
		bool m_DeviceAbandoned = false;
		bool m_GpuStopped = false;
	};

} // namespace Tension::Editor
