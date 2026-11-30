#pragma once

#include "EditorSession.h"

#include "Tension/Core/Layer.h"
#include "Tension/Platform/GraphicsDevice.h"
#include "Tension/Renderer/Renderer.h"

#include <memory>
#include <string>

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

	private:
		bool RunStartup();
		void DrawViewport();
		void EnsureDevice();

		EditorSession m_Session;
		std::unique_ptr<GraphicsDevice> m_Device;
		std::unique_ptr<Renderer> m_Renderer;
		std::unique_ptr<class EditorInterface> m_Interface;
		std::string m_DeviceStatus = "Vulkan device has not been queried";
		bool m_StartupDone = false;
		bool m_AcquireAttempted = false;
	};

} // namespace Tension::Editor
