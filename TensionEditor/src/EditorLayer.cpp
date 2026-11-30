#include "EditorLayer.h"

#include "EditorCommands.h"
#include "EditorInterface.h"

#include "Tension/Core/Application.h"
#include "Tension/Core/CommandLine.h"
#include "Tension/Core/Log.h"
#include "Tension/Platform/Window.h"

#include <iostream>

namespace Tension::Editor
{

	EditorLayer::EditorLayer() : Layer("Editor") {}

	EditorLayer::~EditorLayer() = default;

	bool EditorLayer::RunStartup()
	{
		const ApplicationSpec& spec = Application::Get().GetSpec();
		const CommandLine commandLine(spec.Argc, spec.Argv);

		if (const std::optional<std::string> scene = commandLine.GetString("--scene"))
		{
			if (!m_Session.Load(*scene))
			{
				TN_ERROR("{}", m_Session.GetLastError());
				return false;
			}
		}

		if (const std::optional<std::string> commands = commandLine.GetString("--commands"))
		{
			const std::filesystem::path path(*commands);
			if (!commandLine.HasFlag("--scene") && path.has_parent_path())
				m_Session.SetAssetRoot(path.parent_path());

			const CommandResult result = ExecuteCommandFile(m_Session, path);
			for (const std::string& line : result.Output)
				std::cout << "tension> " << line << std::endl;
			if (!result.Ok)
			{
				const std::string message = result.Error.empty() ? "Command failed" : result.Error;
				std::cout << "tension> error " << message << std::endl;
				TN_ERROR("{}", message);
				return false;
			}
		}

		if (commandLine.HasFlag("--play") && !m_Session.IsPlaying())
		{
			if (!m_Session.EnterPlay())
			{
				TN_ERROR("{}", m_Session.GetLastError());
				return false;
			}
		}

		return true;
	}

	void EditorLayer::EnsureDevice()
	{
		if (m_AcquireAttempted)
			return;

		m_AcquireAttempted = true;
		m_Device = GraphicsDevice::Create(GraphicsApi::Vulkan);
		if (m_Device == nullptr)
		{
			m_DeviceStatus = "Vulkan device was not created";
			return;
		}

		m_Renderer = std::make_unique<Renderer>(*m_Device);
		if (m_Device->TryAcquire())
			m_DeviceStatus = "Vulkan device acquired. The viewport image is rendered on the CPU.";
		else
		{
			m_DeviceStatus = std::string(m_Device->AcquireError());
			TN_WARN("Editor viewport has no Vulkan device: {}", m_DeviceStatus);
		}
	}

	void EditorLayer::DrawViewport()
	{
		if (m_Device == nullptr || m_Renderer == nullptr || !m_Device->IsAcquired())
			return;

		std::string error;
		const RenderWorld world = m_Session.BuildRenderWorld(error);
		if (!error.empty())
			TN_WARN("{}", error);
		m_Renderer->Draw(world);
	}

	void EditorLayer::OnUpdate(Timestep timestep)
	{
		if (!m_StartupDone)
		{
			m_StartupDone = true;
			if (!RunStartup())
			{
				Application::Get().SetExitCode(1);
				Application::Get().Close();
				return;
			}
		}

		m_Session.Tick(timestep);
		if (Application::Get().GetSpec().Headless)
			return;

		Window* window = Application::Get().GetWindow();
		if (window == nullptr)
			return;

		EnsureDevice();
		if (m_Interface == nullptr)
			m_Interface = std::make_unique<EditorInterface>();
		m_Interface->DrawFrame(m_Session, *window, m_DeviceStatus);
		DrawViewport();
	}

} // namespace Tension::Editor
