#include "Tension/Core/Application.h"

#include "Tension/Core/Assert.h"
#include "Tension/Core/CommandLine.h"
#include "Tension/Core/Log.h"
#include "Tension/Platform/Window.h"

namespace Tension
{

	Application* Application::s_Instance = nullptr;

	ApplicationSpec ApplicationSpec::FromCommandLine(std::string name, int argc, char** argv)
	{
		const CommandLine commandLine(argc, argv);

		ApplicationSpec spec;
		spec.Name = std::move(name);
		spec.Argc = argc;
		spec.Argv = argv;
		spec.Headless = commandLine.HasFlag("--headless");

		if (const std::optional<std::uint64_t> frames = commandLine.GetUInt64("--frames"))
			spec.MaxFrames = *frames;
		else if (spec.Headless)
			spec.MaxFrames = 1;

		return spec;
	}

	Application::Application(const ApplicationSpec& spec) : m_Spec(spec)
	{
		if (s_Instance != nullptr)
			Assert::Fail("Application::Application", __FILE__, __LINE__, "An application instance already exists");

		if (!m_Spec.Headless)
		{
			WindowSpec windowSpec;
			windowSpec.Title = m_Spec.Name;
			windowSpec.Width = m_Spec.WindowWidth;
			windowSpec.Height = m_Spec.WindowHeight;
			m_Window = Window::Create(windowSpec);
		}

		s_Instance = this;
		TN_CORE_INFO("Created application {}", m_Spec.Name);
	}

	Application::~Application()
	{
		m_LayerStack.Clear();
		m_Window.reset();
		if (s_Instance == this)
			s_Instance = nullptr;
	}

	void Application::Run()
	{
		TN_CORE_INFO("Starting {}", m_Spec.Name);
		m_Running = true;

		while (m_Running)
		{
			if (m_Window != nullptr)
			{
				m_Window->PollEvents();
				if (m_Window->ShouldClose())
					Close();
			}

			if (!m_Running)
				break;

			const Timestep timestep = m_Timer.Tick();
			const std::size_t layerCount = m_LayerStack.GetCount();
			for (std::size_t index = 0; index < layerCount; ++index)
			{
				Layer* layer = m_LayerStack.GetLayer(index);
				if (layer != nullptr)
					layer->OnUpdate(timestep);
			}

			++m_FrameIndex;
			if (m_Spec.MaxFrames != 0 && m_FrameIndex >= m_Spec.MaxFrames)
				Close();
		}

		TN_CORE_INFO("Stopping {}", m_Spec.Name);
	}

	void Application::Close()
	{
		m_Running = false;
	}

	void Application::SetExitCode(int code)
	{
		m_ExitCode = code;
	}

	void Application::PushLayer(std::unique_ptr<Layer> layer)
	{
		m_LayerStack.PushLayer(std::move(layer));
	}

	void Application::PushOverlay(std::unique_ptr<Layer> overlay)
	{
		m_LayerStack.PushOverlay(std::move(overlay));
	}

	Window* Application::GetWindow() const
	{
		return m_Window.get();
	}

	Application& Application::Get()
	{
		if (s_Instance == nullptr)
			Assert::Fail("Application::Get", __FILE__, __LINE__, "Application does not exist");

		return *s_Instance;
	}

} // namespace Tension
