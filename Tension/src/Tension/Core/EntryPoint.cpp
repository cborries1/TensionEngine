#include "Tension/Core/Application.h"
#include "Tension/Core/Log.h"

#include <cstring>
#include <exception>

// Compiled into TensionEditor and TensionRuntime. The executable defines CreateApplication.

namespace
{

	bool HeadlessArguments(int argc, char** argv)
	{
		for (int index = 1; index < argc; ++index)
		{
			if (argv[index] != nullptr && std::strcmp(argv[index], "--headless") == 0)
				return true;
		}

		return false;
	}

} // namespace

int main(int argc, char** argv)
{
	const bool headless = HeadlessArguments(argc, argv);
	Tension::Log::OpenBesideExecutable();
	Tension::Log::InstallCrashHandler(!headless);

	try
	{
		Tension::Application* application = Tension::CreateApplication(argc, argv);
		if (application == nullptr)
		{
			Tension::Log::ReportFatal("CreateApplication returned null", !headless);
			return 1;
		}

		application->Run();
		const int exitCode = application->GetExitCode();
		delete application;
		return exitCode;
	}
	catch (const std::exception& exception)
	{
		Tension::Log::ReportFatal(exception.what(), !headless);
		return 1;
	}
	catch (...)
	{
		Tension::Log::ReportFatal("Unknown exception", !headless);
		return 1;
	}
}
