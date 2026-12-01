#include "EditorLayer.h"

#include "EditorInterface.h"

#include "Tension/Audio/SoundLibrary.h"
#include "Tension/Core/Application.h"
#include "Tension/Core/CommandLine.h"
#include "Tension/ImGui/ImGuiLayer.h"
#include "Tension/Platform/Window.h"
#include "Tension/Renderer/GraphicsContext.h"
#include "Tension/Renderer/Readback.h"
#include "Tension/Renderer/SceneRenderer.h"

#include <cstdlib>
#include <iostream>

namespace Tension::Editor
{

	namespace
	{

		std::filesystem::path ExecutableDirectory()
		{
			const ApplicationSpec& spec = Application::Get().GetSpec();
			if (spec.Argc <= 0 || spec.Argv == nullptr || spec.Argv[0] == nullptr)
				return {};
			std::error_code error;
			const std::filesystem::path executable = std::filesystem::absolute(spec.Argv[0], error);
			return error ? std::filesystem::path() : executable.parent_path();
		}

		// The value of an environment variable, or empty when it is not set.
		std::string Environment(const char* name)
		{
#if defined(_MSC_VER)
			char* value = nullptr;
			std::size_t length = 0;
			if (_dupenv_s(&value, &length, name) != 0 || value == nullptr)
				return {};
			std::string result(value);
			std::free(value);
			return result;
#else
			const char* value = std::getenv(name);
			return value != nullptr ? std::string(value) : std::string();
#endif
		}

	} // namespace

	std::filesystem::path EditorSettingsDirectory()
	{
		std::filesystem::path base;
#if defined(_WIN32)
		if (const std::string appData = Environment("APPDATA"); !appData.empty())
			base = std::filesystem::path(appData) / "Tension";
#elif defined(__APPLE__)
		if (const std::string home = Environment("HOME"); !home.empty())
			base = std::filesystem::path(home) / "Library" / "Application Support" / "Tension";
#else
		if (const std::string config = Environment("XDG_CONFIG_HOME"); !config.empty())
			base = std::filesystem::path(config) / "tension";
		else if (const std::string home = Environment("HOME"); !home.empty())
			base = std::filesystem::path(home) / ".config" / "tension";
#endif
		std::error_code error;
		if (base.empty())
			base = std::filesystem::current_path(error);
		std::filesystem::create_directories(base, error);
		return base;
	}

	namespace
	{

		std::filesystem::path SamplesDirectory()
		{
			std::error_code error;
			const std::filesystem::path beside = ExecutableDirectory() / "Samples";
			if (std::filesystem::is_directory(beside, error))
				return beside;
#ifdef TENSION_SOURCE_SAMPLES_DIRECTORY
			const std::filesystem::path source(TENSION_SOURCE_SAMPLES_DIRECTORY);
			if (std::filesystem::is_directory(source, error))
				return source;
#endif
			return {};
		}

		std::filesystem::path RuntimeExecutable()
		{
#if defined(_WIN32)
			return ExecutableDirectory() / "TensionRuntime.exe";
#else
			return ExecutableDirectory() / "TensionRuntime";
#endif
		}

	} // namespace

	EditorLayer::EditorLayer() : Layer("Editor")
	{
		Log::SetSink(&EditorLayer::ReceiveLog, this);
		m_CommandHost.Screenshot = [this](const std::filesystem::path& path, std::uint32_t width, std::uint32_t height,
										  std::string& error) { return Screenshot(path, width, height, error); };
	}

	EditorLayer::~EditorLayer()
	{
		Log::SetSink(nullptr, nullptr);
		m_Audio.ClosePlayback();
		m_Interface.reset();
		m_Renderer.reset();
		m_OffscreenGraphics.reset();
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
			m_LoadedScene = true;
		}

		if (const std::optional<std::string> commands = commandLine.GetString("--commands"))
		{
			const std::filesystem::path path(*commands);
			if (!commandLine.HasFlag("--scene") && path.has_parent_path())
				m_Session.SetAssetRoot(path.parent_path());

			const CommandResult result = ExecuteCommandFile(m_Session, path, &m_CommandHost);
			for (const std::string& line : result.Output)
				std::cout << "tension> " << line << std::endl;
			if (!result.Ok)
			{
				const std::string message = result.Error.empty() ? "Command failed" : result.Error;
				std::cout << "tension> error " << message << std::endl;
				TN_ERROR("{}", message);
				return false;
			}
			m_LoadedScene = m_LoadedScene || !m_Session.GetScenePath().empty();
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

	bool EditorLayer::EnsureRenderer(std::string& error)
	{
		if (m_Renderer != nullptr)
			return true;
		if (m_RendererFailed)
		{
			error = m_GraphicsStatus;
			return false;
		}

		GraphicsContext* graphics = Application::Get().GetGraphics();
		if (graphics == nullptr)
		{
			// Headless automation can still take screenshots with an offscreen device.
			if (m_OffscreenGraphics == nullptr)
			{
				GraphicsContextSpec spec;
				spec.Validation = Application::Get().GetSpec().GraphicsValidation;
				std::string createError;
				m_OffscreenGraphics = GraphicsContext::Create(spec, createError);
				if (m_OffscreenGraphics == nullptr)
				{
					const std::string& appError = Application::Get().GetGraphicsError();
					m_GraphicsStatus = appError.empty() ? createError : appError;
					m_RendererFailed = true;
					error = m_GraphicsStatus;
					return false;
				}
			}
			graphics = m_OffscreenGraphics.get();
		}

		auto renderer = std::make_unique<SceneRenderer>(graphics->GetDevice());
		std::string initError;
		if (!renderer->Initialize(initError))
		{
			m_GraphicsStatus = "Renderer failed: " + initError;
			m_RendererFailed = true;
			error = m_GraphicsStatus;
			TN_ERROR("{}", m_GraphicsStatus);
			return false;
		}
		m_Renderer = std::move(renderer);
		m_GraphicsStatus = std::string(graphics->GetAdapterName());
		return true;
	}

	bool EditorLayer::Screenshot(const std::filesystem::path& path, std::uint32_t width, std::uint32_t height,
								 std::string& error)
	{
		if (!EnsureRenderer(error))
			return false;

		m_Session.SetViewportSize(width, height);
		std::string sceneError;
		const RenderScene scene = m_Session.BuildRenderScene(sceneError);
		if (!sceneError.empty())
			TN_WARN("{}", sceneError);
		m_Renderer->Render(scene, width, height);

		Image image;
		if (!m_Renderer->ReadOutput(image, error))
			return false;
		return WritePng(image, path, error);
	}

	void EditorLayer::UpdateAudio()
	{
		const bool playing = m_Session.IsPlaying();
		if (!playing)
		{
			if (m_WasPlaying)
				m_Audio.Stop();
			m_WasPlaying = false;
			return;
		}

		std::string error;
		if (!m_Audio.IsPlaybackOpen() && !m_Audio.OpenPlayback(error))
		{
			static bool s_Warned = false;
			if (!s_Warned)
				TN_WARN("Audio playback is unavailable: {}", error);
			s_Warned = true;
		}

		SoundLibrary& sounds = m_Session.GetSounds();
		if (!m_WasPlaying)
		{
			const std::vector<PlaySound> starting =
				CollectPlaySounds(m_Session.GetScene(), sounds, m_Session.GetAssetRoot(), error);
			if (!error.empty())
				TN_WARN("{}", error);
			for (const PlaySound& sound : starting)
			{
				if (sound.Clip != nullptr)
					m_Audio.Start(*sound.Clip, sound.Volume, sound.Loop);
			}
		}
		m_WasPlaying = true;

		for (const SoundRequest& request : m_Session.TakePlaySounds())
		{
			const std::filesystem::path path = m_Session.ResolveAsset(request.Path);
			if (path.empty())
			{
				TN_WARN("PlaySound: {} was not found", request.Path);
				continue;
			}
			std::string loadError;
			if (const AudioClip* clip = sounds.Load(path, loadError))
				m_Audio.Start(*clip, request.Volume, request.Loop);
			else
				TN_WARN("PlaySound: {}", loadError);
		}
	}

	void EditorLayer::NoteScriptError()
	{
		const std::string& scriptError = m_Session.GetScene().GetLastScriptError();
		if (scriptError.empty() || scriptError == m_NotedScriptError)
			return;
		m_NotedScriptError = scriptError;
	}

	void EditorLayer::OnUpdate(Timestep timestep)
	{
		Application& application = Application::Get();
		if (!m_StartupDone)
		{
			m_StartupDone = true;
			if (!RunStartup() && application.GetSpec().Headless)
			{
				application.SetExitCode(1);
				application.Close();
				return;
			}
		}

		if (m_Interface != nullptr)
			m_Session.SetPlayInput(&m_Interface->GetGameInput(), m_Interface->GetGameViewSize());
		m_Session.Tick(timestep);
		NoteScriptError();
		if (!application.GetSpec().Headless)
			UpdateAudio();

		if (m_Interface != nullptr && m_Interface->IsExitConfirmed())
			application.Close();
	}

	void EditorLayer::OnImGuiRender()
	{
		Application& application = Application::Get();
		if (m_Interface == nullptr)
		{
			std::string error;
			EnsureRenderer(error);
			m_Interface = std::make_unique<EditorInterface>();
			EditorServices services;
			services.ImGui = application.GetImGui();
			services.SettingsDirectory = EditorSettingsDirectory();
			services.SamplesDirectory = SamplesDirectory();
			services.RuntimeExecutable = RuntimeExecutable();
			m_Interface->Initialize(services, !m_LoadedScene);
		}

		EditorServices services;
		services.Renderer = m_Renderer.get();
		services.ImGui = application.GetImGui();
		services.TargetWindow = application.GetWindow();
		services.Console = &m_Console;
		services.GraphicsStatus = m_GraphicsStatus;
		if (GraphicsContext* graphics = application.GetGraphics())
			services.AdapterName = std::string(graphics->GetAdapterName());
		services.SettingsDirectory = EditorSettingsDirectory();
		services.SamplesDirectory = SamplesDirectory();
		services.RuntimeExecutable = RuntimeExecutable();
		m_Interface->Draw(m_Session, services);
	}

	bool EditorLayer::OnCloseRequested()
	{
		if (m_Interface == nullptr)
			return true;
		return m_Interface->RequestClose(m_Session) || m_Interface->IsExitConfirmed();
	}

} // namespace Tension::Editor
