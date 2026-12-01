#include "EditorApplication.h"
#include "EditorLayer.h"

#include "Tension/Core/Application.h"

#include <memory>

namespace Tension
{

	Application* CreateApplication(int argc, char** argv)
	{
		ApplicationSpec spec = ApplicationSpec::FromCommandLine("Tension Editor", argc, argv);
		if (!spec.Headless)
		{
			spec.WindowWidth = 1600;
			spec.WindowHeight = 900;
			spec.WindowMaximized = true;
			spec.Docking = true;
			spec.ImGuiIniPath = (Editor::EditorSettingsDirectory() / "editor-layout.ini").string();
		}
		auto* application = new Editor::EditorApplication(spec);
		application->PushLayer(std::make_unique<Editor::EditorLayer>());
		return application;
	}

} // namespace Tension
