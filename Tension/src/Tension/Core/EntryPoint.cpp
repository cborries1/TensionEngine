#include "Tension/Core/Application.h"
#include "Tension/Core/Log.h"

#include <exception>

// Compiled into TensionEditor and TensionRuntime. The executable defines CreateApplication.

int main(int argc, char** argv)
{
	try
	{
		Tension::Application* application = Tension::CreateApplication(argc, argv);
		if (application == nullptr)
		{
			Tension::Log::Write(Tension::LogLevel::Error, Tension::LogChannel::Core, "CreateApplication returned null");
			return 1;
		}

		application->Run();
		const int exitCode = application->GetExitCode();
		delete application;
		return exitCode;
	}
	catch (const std::exception& exception)
	{
		Tension::Log::Write(Tension::LogLevel::Error, Tension::LogChannel::Core, exception.what());
		return 1;
	}
}
