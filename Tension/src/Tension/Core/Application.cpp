#include "Tension/Core/Application.h"

#include "Tension/Core/Assert.h"
#include "Tension/Core/CommandLine.h"
#include "Tension/Core/Log.h"
#include "Tension/ImGui/ImGuiLayer.h"
#include "Tension/Platform/Window.h"
#include "Tension/Renderer/GraphicsContext.h"

#include <nvrhi/nvrhi.h>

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
		spec.GraphicsValidation = commandLine.HasFlag("--validation");
		if (commandLine.HasFlag("--no-vsync"))
			spec.VSync = false;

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
		s_Instance = this;

		if (!m_Spec.Headless)
		{
			WindowSpec windowSpec;
			windowSpec.Title = m_Spec.Name;
			windowSpec.Width = m_Spec.WindowWidth;
			windowSpec.Height = m_Spec.WindowHeight;
			windowSpec.Maximized = m_Spec.WindowMaximized;
			windowSpec.Fullscreen = m_Spec.Fullscreen;
			m_Window = Window::Create(windowSpec);

			GraphicsContextSpec graphicsSpec;
			graphicsSpec.TargetWindow = m_Window.get();
			graphicsSpec.VSync = m_Spec.VSync;
			graphicsSpec.Validation = m_Spec.GraphicsValidation;
			m_Graphics = GraphicsContext::Create(graphicsSpec, m_GraphicsError);
			if (m_Graphics == nullptr)
				TN_CORE_ERROR("Graphics unavailable: {}", m_GraphicsError);
			else
			{
				m_ImGui = std::make_unique<ImGuiLayer>(*m_Window, *m_Graphics);
				std::string imguiError;
				if (!m_ImGui->Initialize(m_Spec.Docking, m_Spec.ImGuiIniPath, imguiError))
				{
					TN_CORE_ERROR("Interface unavailable: {}", imguiError);
					m_ImGui.reset();
				}
			}
		}

		TN_CORE_INFO("Created application {}", m_Spec.Name);
	}

	Application::~Application()
	{
		if (m_Graphics != nullptr)
			m_Graphics->WaitIdle();
		m_LayerStack.Clear();
		m_ImGui.reset();
		m_Graphics.reset();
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
				m_Window->BeginInputFrame();
				m_Window->PollEvents();
				if (m_Window->ShouldClose())
				{
					bool allowed = true;
					for (std::size_t index = 0; index < m_LayerStack.GetCount(); ++index)
					{
						if (Layer* layer = m_LayerStack.GetLayer(index))
							allowed = layer->OnCloseRequested() && allowed;
					}
					if (allowed)
						Close();
					else
						m_Window->SetShouldClose(false);
				}
				// A minimized window has no swapchain. Sleep on events instead of spinning.
				while (m_Running && (m_Window->GetWidth() == 0 || m_Window->GetHeight() == 0))
				{
					m_Window->WaitEvents(0.1);
					if (m_Window->ShouldClose())
						Close();
				}
			}

			if (!m_Running)
				break;

			RunFrame(m_Timer.Tick());

			++m_FrameIndex;
			if (m_Spec.MaxFrames != 0 && m_FrameIndex >= m_Spec.MaxFrames)
				Close();
		}

		if (m_Graphics != nullptr)
			m_Graphics->WaitIdle();
		TN_CORE_INFO("Stopping {}", m_Spec.Name);
	}

	void Application::RunFrame(Timestep timestep)
	{
		const bool frameReady = m_Graphics != nullptr && m_Graphics->BeginFrame();
		if (frameReady && m_ImGui != nullptr)
			m_ImGui->BeginFrame();

		const std::size_t layerCount = m_LayerStack.GetCount();
		for (std::size_t index = 0; index < layerCount; ++index)
		{
			if (Layer* layer = m_LayerStack.GetLayer(index))
				layer->OnUpdate(timestep);
		}

		if (!frameReady)
			return;

		if (m_ImGui != nullptr)
		{
			for (std::size_t index = 0; index < m_LayerStack.GetCount(); ++index)
			{
				if (Layer* layer = m_LayerStack.GetLayer(index))
					layer->OnImGuiRender();
			}
		}

		if (m_Graphics->HasSwapchain())
		{
			nvrhi::IDevice* device = m_Graphics->GetDevice();
			nvrhi::CommandListHandle clear = device->createCommandList();
			clear->open();
			clear->clearTextureFloat(m_Graphics->GetBackBuffer(), nvrhi::AllSubresources,
									 nvrhi::Color(0.08f, 0.08f, 0.09f, 1.0f));
			clear->close();
			device->executeCommandList(clear);

			if (m_ImGui != nullptr)
				m_ImGui->EndFrame(m_Graphics->GetBackBufferFramebuffer());
		}
		else if (m_ImGui != nullptr)
			m_ImGui->EndFrame(nullptr);

		m_Graphics->Present();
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

	GraphicsContext* Application::GetGraphics() const
	{
		return m_Graphics.get();
	}

	ImGuiLayer* Application::GetImGui() const
	{
		return m_ImGui.get();
	}

	Application& Application::Get()
	{
		if (s_Instance == nullptr)
			Assert::Fail("Application::Get", __FILE__, __LINE__, "Application does not exist");

		return *s_Instance;
	}

} // namespace Tension
