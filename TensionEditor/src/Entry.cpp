#include "EditorApplication.h"
#include "EditorLayer.h"

#include "Tension/Core/Application.h"

#include <memory>

namespace Tension
{

	Application* CreateApplication(int argc, char** argv)
	{
		const ApplicationSpec spec = ApplicationSpec::FromCommandLine("Tension Editor", argc, argv);
		auto* application = new Editor::EditorApplication(spec);
		application->PushLayer(std::make_unique<Editor::EditorLayer>());
		return application;
	}

} // namespace Tension
