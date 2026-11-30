#pragma once

#include "EditorSession.h"

#include "Tension/Core/Layer.h"
#include "Tension/Platform/GraphicsDevice.h"
#include "Tension/Renderer/Renderer.h"

#include <memory>

namespace Tension::Editor
{

	// Runs the editor session. --scene loads a scene, --commands runs a command file, and --play
	// enters play after those commands. Headless runs do not open a viewport draw.
	class EditorLayer : public Layer
	{
	public:
		EditorLayer();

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

		EditorSession m_Session;
		std::unique_ptr<GraphicsDevice> m_Device;
		std::unique_ptr<Renderer> m_Renderer;
		bool m_StartupDone = false;
		bool m_AcquireAttempted = false;
	};

} // namespace Tension::Editor
