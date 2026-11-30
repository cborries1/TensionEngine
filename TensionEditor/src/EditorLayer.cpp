#include "EditorLayer.h"

#include "EditorCommands.h"
#include "EditorInterface.h"

#include "Tension/Core/Application.h"
#include "Tension/Core/CommandLine.h"
#include "Tension/Core/FaultGuard.h"
#include "Tension/Core/Log.h"
#include "Tension/Platform/Window.h"

#include <filesystem>
#include <iostream>

namespace Tension::Editor
{

	EditorLayer::EditorLayer() : Layer("Editor")
	{
		Log::SetSink(&EditorLayer::ReceiveLog, this);
	}

	EditorLayer::~EditorLayer()
	{
		Log::SetSink(nullptr, nullptr);
	}

	void EditorLayer::ReceiveLog(::Tension::LogLevel level, ::Tension::LogChannel channel, std::string_view message,
								 void* user)
	{
		(void)channel;
		if (user == nullptr || message.empty())
			return;

		static_cast<EditorLayer*>(user)->m_Console.Push(level, message);
	}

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

	void EditorLayer::AcquireJob(void* data)
	{
		auto* layer = static_cast<EditorLayer*>(data);
		layer->m_Device = GraphicsDevice::Create(GraphicsApi::Vulkan);
		if (layer->m_Device == nullptr)
		{
			layer->m_DeviceStatus = "Vulkan device was not created";
			return;
		}

		layer->m_Renderer = std::make_unique<Renderer>(*layer->m_Device);
		if (layer->m_Device->TryAcquire())
			layer->m_DeviceStatus = "Vulkan device acquired";
		else
			layer->m_DeviceStatus = std::string(layer->m_Device->AcquireError());
	}

	void EditorLayer::EnsureDevice()
	{
		if (m_AcquireAttempted || m_DeviceAbandoned)
			return;

		m_AcquireAttempted = true;
		std::string fault;
		if (!FaultGuard::Run(&EditorLayer::AcquireJob, this, fault))
		{
			AbandonDevice();
			m_DeviceStatus = fault.empty() ? "Vulkan device fault" : fault;
			TN_ERROR("{}", m_DeviceStatus);
			return;
		}

		if (m_Device != nullptr && m_Device->IsAcquired())
			TN_INFO("{}", m_DeviceStatus);
		else
			TN_WARN("{}", m_DeviceStatus);
	}

	void EditorLayer::SubmitJob(void* data)
	{
		auto* layer = static_cast<EditorLayer*>(data);
		layer->m_RenderOk = false;
		layer->m_FrameError.clear();
		if (layer->m_RenderTarget == nullptr || layer->m_Device == nullptr || layer->m_Renderer == nullptr ||
			!layer->m_Device->IsAcquired())
			return;

		std::string worldError;
		const RenderWorld world = layer->m_Session.BuildRenderWorld(worldError);
		if (world.Width != layer->m_RenderWidth || world.Height != layer->m_RenderHeight || world.Width == 0 ||
			world.Height == 0)
		{
			layer->m_FrameError = "Viewport size does not match the renderer frame";
			return;
		}
		if (worldError != layer->m_LoggedWorldError)
		{
			layer->m_LoggedWorldError = worldError;
			if (!worldError.empty())
				TN_WARN("{}", worldError);
		}

		const RenderSubmission submission = layer->m_Renderer->Draw(world);
		if (submission.Gpu != GpuSubmitStatus::Submitted)
		{
			if (submission.Gpu == GpuSubmitStatus::Failed)
				layer->m_FrameError = submission.Error.empty() ? "Vulkan frame failed" : submission.Error;
			return;
		}

		const std::size_t byteCount =
			static_cast<std::size_t>(world.Width) * static_cast<std::size_t>(world.Height) * 4;
		std::vector<std::uint8_t> pixels(byteCount);
		std::string readError;
		if (!layer->m_Device->ReadPresentedImage(pixels.data(), world.Width, world.Height, readError))
		{
			layer->m_FrameError = readError.empty() ? "Vulkan frame readback failed" : readError;
			return;
		}

		*layer->m_RenderTarget = std::move(pixels);
		layer->m_RenderOk = true;
	}

	bool EditorLayer::RenderViewport(void* user, std::uint32_t width, std::uint32_t height,
									 std::vector<std::uint8_t>& rgba)
	{
		auto* layer = static_cast<EditorLayer*>(user);
		if (layer == nullptr || width == 0 || height == 0 || layer->m_DeviceAbandoned || layer->m_Device == nullptr ||
			layer->m_Renderer == nullptr || !layer->m_Device->IsAcquired())
			return false;

		layer->m_RenderWidth = width;
		layer->m_RenderHeight = height;
		layer->m_RenderTarget = &rgba;
		layer->m_RenderOk = false;
		std::string fault;
		const bool ran = FaultGuard::Run(&EditorLayer::SubmitJob, layer, fault);
		layer->m_RenderTarget = nullptr;
		if (!ran)
		{
			layer->AbandonDevice();
			layer->m_DeviceStatus = fault.empty() ? "Vulkan frame fault" : fault;
			TN_ERROR("{}", layer->m_DeviceStatus);
			return false;
		}

		if (!layer->m_RenderOk)
		{
			if (!layer->m_FrameError.empty() && layer->m_FrameError != layer->m_LoggedFrameError)
			{
				layer->m_LoggedFrameError = layer->m_FrameError;
				layer->m_DeviceStatus = layer->m_FrameError;
				TN_ERROR("{}", layer->m_FrameError);
			}
			return false;
		}

		layer->m_FrameError.clear();
		layer->m_LoggedFrameError.clear();
		layer->m_DeviceStatus = "Vulkan device acquired";
		return true;
	}

	void EditorLayer::AbandonDevice()
	{
		// A fault inside the driver leaves the device unsafe to destroy.
		m_DeviceAbandoned = true;
		m_RenderOk = false;
		m_Renderer.release();
		m_Device.release();
	}

	void EditorLayer::NoteScriptError()
	{
		const std::string& scriptError = m_Session.GetScene().GetLastScriptError();
		if (scriptError.empty() || scriptError == m_NotedScriptError)
			return;

		m_NotedScriptError = scriptError;
		TN_ERROR("{}", scriptError);
	}

	void EditorLayer::UpdateSound()
	{
		if (!m_Session.IsPlaying())
		{
			if (m_SoundStarted)
			{
				m_Audio.ClosePlayback();
				m_SoundStarted = false;
			}
			return;
		}

		if (m_SoundStarted)
			return;

		m_SoundStarted = true;
		std::string error;
		const std::vector<PlaySound> sounds = m_Session.CollectPlaySounds(error);
		if (!error.empty())
			TN_WARN("{}", error);
		if (sounds.empty())
			return;

		if (!m_Audio.OpenPlayback(error))
		{
			TN_WARN("{}", error.empty() ? "Sound playback device did not open" : error);
			return;
		}

		for (const PlaySound& sound : sounds)
		{
			if (sound.Clip != nullptr)
				m_Audio.Start(*sound.Clip, sound.Volume, sound.Loop);
		}
	}

	void EditorLayer::OnUpdate(Timestep timestep)
	{
		if (!m_StartupDone)
		{
			m_StartupDone = true;
			if (!RunStartup())
			{
				if (Application::Get().GetSpec().Headless)
				{
					Application::Get().SetExitCode(1);
					Application::Get().Close();
				}
				return;
			}
		}

		m_Session.Tick(timestep);
		NoteScriptError();
		if (Application::Get().GetSpec().Headless)
			return;

		UpdateSound();
		Window* window = Application::Get().GetWindow();
		if (window == nullptr)
			return;

		EnsureDevice();
		if (m_Interface == nullptr)
			m_Interface = std::make_unique<EditorInterface>();

		m_Interface->DrawFrame(m_Session, *window, m_DeviceStatus, &m_Console, &EditorLayer::RenderViewport, this);
	}

} // namespace Tension::Editor
