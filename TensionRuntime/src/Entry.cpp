#include "RuntimeApplication.h"

#include "Tension/Core/Application.h"

namespace Tension
{

	Application* CreateApplication(int argc, char** argv)
	{
		const ApplicationSpec spec = ApplicationSpec::FromCommandLine("Tension Runtime", argc, argv);
		return new RuntimeApplication(spec);
	}

} // namespace Tension
