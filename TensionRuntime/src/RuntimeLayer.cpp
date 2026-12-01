#include "RuntimeLayer.h"

#include "Tension/Core/Application.h"
#include "Tension/Core/Log.h"
#include "Tension/ImGui/GameUi.h"
#include "Tension/ImGui/ImGuiLayer.h"
#include "Tension/ImGui/ImGuiRenderer.h"
#include "Tension/Platform/Window.h"
#include "Tension/Renderer/GraphicsContext.h"
#include "Tension/Renderer/SceneRenderer.h"
#include "Tension/Scene/SceneDocument.h"
#include "Tension/Scene/SceneView.h"

#include <imgui.h>

namespace Tension
{

	RuntimeLayer::RuntimeLayer(std::filesystem::path scenePath) : Layer("Runtime"), m_ScenePath(std::move(scenePath)) {}

	RuntimeLayer::~RuntimeLayer()
	{
		m_Audio.ClosePlayback();
	}

	bool RuntimeLayer::LoadScene(const std::filesystem::path& path)
	{
		const SceneDocumentResult loaded = SceneDocument::Load(m_Scene, path);
		if (!loaded.Ok)
		{
			m_LastError = path.generic_string() + ": " + (loaded.Error.empty() ? "scene was not loaded" : loaded.Error);
			TN_ERROR("{}", m_LastError);
			return false;
		}

		m_ScenePath = path;
		m_AssetRoot = path.parent_path();
		m_Loaded = true;
		m_SoundsStarted = false;
		m_Audio.Stop();
		TN_INFO("Playing scene {}", path.generic_string());
		return true;
	}

	void RuntimeLayer::StartSounds()
	{
		m_SoundsStarted = true;
		std::string error;
		const std::vector<PlaySound> sounds = CollectPlaySounds(m_Scene, m_Sounds, m_AssetRoot, error);
		if (!error.empty())
			TN_WARN("{}", error);
		for (const PlaySound& sound : sounds)
		{
			if (sound.Clip != nullptr)
				m_Audio.Start(*sound.Clip, sound.Volume, sound.Loop);
		}
	}

	void RuntimeLayer::PlayRequestedSounds()
	{
		for (const SoundRequest& request : m_Scene.TakeSoundRequests())
		{
			const std::filesystem::path path = ResolveSceneAsset(request.Path, m_AssetRoot);
			if (path.empty())
			{
				TN_WARN("PlaySound: {} was not found", request.Path);
				continue;
			}
			std::string error;
			if (const AudioClip* clip = m_Sounds.Load(path, error))
				m_Audio.Start(*clip, request.Volume, request.Loop);
			else
				TN_WARN("PlaySound: {}", error);
		}
	}

	void RuntimeLayer::OnUpdate(Timestep timestep)
	{
		Application& application = Application::Get();
		const bool headless = application.GetSpec().Headless;
		if (!m_Started)
		{
			m_Started = true;
			if (!m_ScenePath.empty() && !LoadScene(m_ScenePath) && headless)
			{
				application.SetExitCode(1);
				application.Close();
				return;
			}
			if (!headless)
			{
				std::string error;
				if (!m_Audio.OpenPlayback(error))
					TN_WARN("Audio playback is unavailable: {}", error);
			}
		}

		if (!m_Loaded && !m_ScenePath.empty())
			return;

		Window* window = application.GetWindow();
		if (window != nullptr)
		{
			const InputState& input = window->GetInput();
			if ((input.WasKeyPressed(Key::Enter) && input.IsKeyDown(Key::LeftAlt)) || input.WasKeyPressed(Key::F11))
				window->SetFullscreen(!window->IsFullscreen());
			m_Scene.SetInput(&input);
			m_Scene.SetViewSize(
				Vector2(static_cast<float>(window->GetWidth()), static_cast<float>(window->GetHeight())));
		}

		m_Scene.OnUpdate(timestep);

		if (!headless)
		{
			if (!m_SoundsStarted)
				StartSounds();
			PlayRequestedSounds();
		}
		else
			m_Scene.TakeSoundRequests();

		if (const std::optional<std::string> request = m_Scene.TakeSceneRequest())
		{
			const std::filesystem::path next = ResolveSceneAsset(*request, m_AssetRoot);
			if (next.empty())
				TN_ERROR("LoadScene: {} was not found", *request);
			else
				LoadScene(next);
		}

		if (m_Scene.IsQuitRequested())
			application.Close();
	}

	void RuntimeLayer::OnImGuiRender()
	{
		Application& application = Application::Get();
		GraphicsContext* graphics = application.GetGraphics();
		Window* window = application.GetWindow();
		ImGuiLayer* imgui = application.GetImGui();
		if (graphics == nullptr || window == nullptr)
			return;

		const ImGuiIO& io = ImGui::GetIO();
		ImDrawList* background = ImGui::GetBackgroundDrawList();
		ImDrawList* foreground = ImGui::GetForegroundDrawList();

		if (!m_LastError.empty() && !m_Loaded)
		{
			const ImVec2 size = io.DisplaySize;
			background->AddRectFilled(ImVec2(0.0f, 0.0f), size, IM_COL32(24, 25, 28, 255));
			const std::string message = "The game could not start.\n\n" + m_LastError;
			foreground->AddText(ImVec2(40.0f, 40.0f), IM_COL32(238, 92, 86, 255), message.c_str());
			return;
		}

		if (m_Renderer == nullptr && !m_RendererFailed)
		{
			auto renderer = std::make_unique<SceneRenderer>(graphics->GetDevice());
			std::string error;
			if (renderer->Initialize(error))
				m_Renderer = std::move(renderer);
			else
			{
				m_RendererFailed = true;
				m_LastError = "Renderer failed: " + error;
				TN_ERROR("{}", m_LastError);
			}
		}
		if (m_Renderer == nullptr)
			return;

		const std::uint32_t width = window->GetWidth();
		const std::uint32_t height = window->GetHeight();
		const float aspect = static_cast<float>(width) / static_cast<float>(std::max(height, 1u));
		Camera camera;
		if (!MakePlayCamera(m_Scene, aspect, camera))
			camera = DefaultSceneCamera(aspect);

		SceneAssets assets;
		assets.Meshes = &m_Meshes;
		assets.Textures = &m_Textures;
		assets.Environments = &m_Environments;
		assets.AssetRoot = m_AssetRoot;
		std::string error;
		const RenderScene scene = BuildRenderScene(m_Scene, assets, camera, Entity{}, error);
		if (error != m_LoggedRenderError)
		{
			m_LoggedRenderError = error;
			if (!error.empty())
				TN_WARN("{}", error);
		}

		m_Renderer->Render(scene, width, height);
		background->AddImage(ImGuiRenderer::ToTextureId(m_Renderer->GetOutput()), ImVec2(0.0f, 0.0f), io.DisplaySize);

		ImFont* font = imgui != nullptr ? imgui->GetFont(FontRole::Regular) : nullptr;
		const float scale = io.DisplayFramebufferScale.x > 0.0f ? 1.0f / io.DisplayFramebufferScale.x : 1.0f;
		DrawGameUi(foreground, font, Vector2(0.0f), scale, m_Scene.GetUiCommands());
	}

} // namespace Tension
