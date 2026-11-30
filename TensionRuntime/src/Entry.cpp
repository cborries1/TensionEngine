#include "RuntimeApplication.h"
#include "RuntimeLayer.h"

#include "Tension/Core/Application.h"
#include "Tension/Core/CommandLine.h"

#include <filesystem>

namespace Tension
{

	namespace
	{

		std::filesystem::path ScenePath(int argc, char** argv)
		{
			const CommandLine commandLine(argc, argv);
			if (const std::optional<std::string> scene = commandLine.GetString("--scene"))
				return *scene;

			if (argc <= 0 || argv == nullptr || argv[0] == nullptr)
				return {};

			std::error_code error;
			const std::filesystem::path beside =
				std::filesystem::absolute(argv[0], error).parent_path() / "game.tscene";
			if (!error && std::filesystem::is_regular_file(beside))
				return beside;
			return {};
		}

	} // namespace

	Application* CreateApplication(int argc, char** argv)
	{
		const ApplicationSpec spec = ApplicationSpec::FromCommandLine("Tension Runtime", argc, argv);
		auto* application = new RuntimeApplication(spec);
		application->PushLayer(std::make_unique<RuntimeLayer>(ScenePath(argc, argv)));
		return application;
	}

} // namespace Tension
