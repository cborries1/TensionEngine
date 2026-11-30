#pragma once

#include "Tension/Core/LayerStack.h"
#include "Tension/Core/Timestep.h"

#include <cstdint>
#include <memory>
#include <string>

namespace Tension
{

	class Window;

	struct ApplicationSpec
	{
		std::string Name = "Tension";
		bool Headless = false;
		std::uint64_t MaxFrames = 0;
		std::uint32_t WindowWidth = 1280;
		std::uint32_t WindowHeight = 720;
		int Argc = 0;
		char** Argv = nullptr;

		// Headless hosts default to one frame so a process without a window exits.
		// MaxFrames of 0 means run until Close. An explicit --frames value is kept, including 0.
		static ApplicationSpec FromCommandLine(std::string name, int argc, char** argv);
	};

	class Application
	{
	public:
		explicit Application(const ApplicationSpec& spec);
		virtual ~Application();

		Application(const Application&) = delete;
		Application& operator=(const Application&) = delete;
		Application(Application&&) = delete;
		Application& operator=(Application&&) = delete;

		void Run();
		void Close();
		void SetExitCode(int code);
		int GetExitCode() const
		{
			return m_ExitCode;
		}

		void PushLayer(std::unique_ptr<Layer> layer);
		void PushOverlay(std::unique_ptr<Layer> overlay);

		Window* GetWindow() const;
		const ApplicationSpec& GetSpec() const
		{
			return m_Spec;
		}
		std::uint64_t GetFrameIndex() const
		{
			return m_FrameIndex;
		}

		static Application& Get();

	private:
		ApplicationSpec m_Spec;
		std::unique_ptr<Window> m_Window;
		LayerStack m_LayerStack;
		Timer m_Timer;
		bool m_Running = false;
		int m_ExitCode = 0;
		std::uint64_t m_FrameIndex = 0;

		static Application* s_Instance;
	};

	Application* CreateApplication(int argc, char** argv);

} // namespace Tension
