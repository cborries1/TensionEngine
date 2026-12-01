#pragma once

#include "Tension/Core/LayerStack.h"
#include "Tension/Core/Timestep.h"

#include <cstdint>
#include <memory>
#include <string>

namespace Tension
{

	class Window;
	class GraphicsContext;
	class ImGuiLayer;

	struct ApplicationSpec
	{
		std::string Name = "Tension";
		bool Headless = false;
		std::uint64_t MaxFrames = 0;
		std::uint32_t WindowWidth = 1280;
		std::uint32_t WindowHeight = 720;
		bool WindowMaximized = false;
		bool Fullscreen = false;
		bool VSync = true;
		// Enables Vulkan validation layers when installed. Set by --validation.
		bool GraphicsValidation = false;
		bool Docking = false;
		// Dear ImGui layout file. Empty keeps the layout in memory.
		std::string ImGuiIniPath;
		int Argc = 0;
		char** Argv = nullptr;

		// Headless hosts default to one frame so a process without a window exits.
		// MaxFrames of 0 means run until Close. An explicit --frames value is kept, including 0.
		static ApplicationSpec FromCommandLine(std::string name, int argc, char** argv);
	};

	// Owns the window, the graphics device, and Dear ImGui, and runs the layer stack.
	// A headless application has none of the three. Each frame: poll input, OnUpdate for every
	// layer, OnImGuiRender for every layer, then draw Dear ImGui to the swapchain and present.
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
		// Null when headless or when no GPU could be opened. GetGraphicsError says why.
		GraphicsContext* GetGraphics() const;
		const std::string& GetGraphicsError() const
		{
			return m_GraphicsError;
		}
		ImGuiLayer* GetImGui() const;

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
		void RunFrame(Timestep timestep);

		ApplicationSpec m_Spec;
		std::unique_ptr<Window> m_Window;
		std::unique_ptr<GraphicsContext> m_Graphics;
		std::unique_ptr<ImGuiLayer> m_ImGui;
		std::string m_GraphicsError;
		LayerStack m_LayerStack;
		Timer m_Timer;
		bool m_Running = false;
		int m_ExitCode = 0;
		std::uint64_t m_FrameIndex = 0;

		static Application* s_Instance;
	};

	Application* CreateApplication(int argc, char** argv);

} // namespace Tension
