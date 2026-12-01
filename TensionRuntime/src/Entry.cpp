#include "RuntimeApplication.h"
#include "RuntimeLayer.h"

#include "Tension/Core/Application.h"
#include "Tension/Core/CommandLine.h"
#include "Tension/Core/GameConfig.h"
#include "Tension/Core/Log.h"

#include <filesystem>

namespace Tension
{

	namespace
	{

		std::filesystem::path ExecutableDirectory(int argc, char** argv)
		{
			if (argc <= 0 || argv == nullptr || argv[0] == nullptr)
				return {};
			std::error_code error;
			const std::filesystem::path executable = std::filesystem::absolute(argv[0], error);
			return error ? std::filesystem::path() : executable.parent_path();
		}

	} // namespace

	// The scene comes from --scene, then from game.cfg beside the executable (an exported game),
	// then from game.tscene beside the executable.
	Application* CreateApplication(int argc, char** argv)
	{
		ApplicationSpec spec = ApplicationSpec::FromCommandLine("Tension Runtime", argc, argv);
		const CommandLine commandLine(argc, argv);
		const std::filesystem::path directory = ExecutableDirectory(argc, argv);

		std::filesystem::path scene;
		std::error_code error;
		if (const std::optional<std::string> argument = commandLine.GetString("--scene"))
			scene = *argument;
		else if (std::filesystem::is_regular_file(directory / GameConfig::FileName, error))
		{
			GameConfig config;
			std::string configError;
			if (GameConfig::Load(directory / GameConfig::FileName, config, configError))
			{
				spec.Name = config.Title;
				spec.WindowWidth = config.Width;
				spec.WindowHeight = config.Height;
				spec.Fullscreen = config.Fullscreen;
				spec.VSync = config.VSync && spec.VSync;
				scene = directory / config.StartScene;
			}
			else
				TN_ERROR("{}", configError);
		}
		else if (std::filesystem::is_regular_file(directory / "game.tscene", error))
			scene = directory / "game.tscene";

		if (commandLine.HasFlag("--fullscreen"))
			spec.Fullscreen = true;

		auto* application = new RuntimeApplication(spec);
		application->PushLayer(std::make_unique<RuntimeLayer>(scene));
		return application;
	}

} // namespace Tension
