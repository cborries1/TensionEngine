#include "RuntimeLayer.h"

#include "Tension/Core/Application.h"
#include "Tension/Core/FaultGuard.h"
#include "Tension/Core/Log.h"
#include "Tension/Platform/GraphicsDevice.h"
#include "Tension/Platform/Window.h"
#include "Tension/Renderer/Renderer.h"
#include "Tension/Renderer/ScenePicture.h"
#include "Tension/Scene/SceneDocument.h"
#include "Tension/Scene/SceneView.h"

namespace Tension
{

	RuntimeLayer::RuntimeLayer(std::filesystem::path scenePath) : Layer("Runtime"), m_ScenePath(std::move(scenePath)) {}

	RuntimeLayer::~RuntimeLayer() = default;

	void RuntimeLayer::OnUpdate(Timestep timestep)
	{
		if (!m_Started)
		{
			m_Started = true;
			if (!m_ScenePath.empty())
			{
				const SceneDocumentResult loaded = SceneDocument::Load(m_Scene, m_ScenePath);
				if (!loaded.Ok)
				{
					m_LastError = loaded.Error.empty() ? "Scene was not loaded" : loaded.Error;
					TN_ERROR("{}", m_LastError);
					Application::Get().SetExitCode(1);
					Application::Get().Close();
					return;
				}

				m_Loaded = true;
				TN_INFO("Playing scene {}", m_ScenePath.string());
			}
		}

		if (m_Loaded || m_ScenePath.empty())
			m_Scene.OnUpdate(timestep);

		if (!Application::Get().GetSpec().Headless && (m_Loaded || m_ScenePath.empty()) && !m_SoundStarted)
		{
			m_SoundStarted = true;
			std::string soundError;
			const std::filesystem::path root =
				m_ScenePath.empty() ? std::filesystem::path{} : m_ScenePath.parent_path();
			const std::vector<PlaySound> sounds = CollectPlaySounds(m_Scene, m_Sounds, root, soundError);
			if (!soundError.empty())
				TN_WARN("{}", soundError);
			if (!sounds.empty())
			{
				if (!m_Audio.OpenPlayback(soundError))
					TN_WARN("{}", soundError.empty() ? "Sound playback device did not open" : soundError);
				else
				{
					for (const PlaySound& sound : sounds)
					{
						if (sound.Clip != nullptr)
							m_Audio.Start(*sound.Clip, sound.Volume, sound.Loop);
					}
				}
			}
		}

		Present();
	}

	void RuntimeLayer::AcquireJob(void* data)
	{
		auto* layer = static_cast<RuntimeLayer*>(data);
		layer->m_Device = GraphicsDevice::Create(GraphicsApi::Vulkan);
		layer->m_Renderer = std::make_unique<Renderer>(*layer->m_Device);
		if (layer->m_Device->TryAcquire())
			layer->m_DeviceStatus = "Vulkan device acquired";
		else
			layer->m_DeviceStatus = std::string(layer->m_Device->AcquireError());
	}

	void RuntimeLayer::EnsureDevice()
	{
		if (m_AcquireAttempted || m_DeviceAbandoned)
			return;

		m_AcquireAttempted = true;
		std::string fault;
		if (!FaultGuard::Run(&RuntimeLayer::AcquireJob, this, fault))
		{
			m_DeviceAbandoned = true;
			m_Renderer.reset();
			m_Device.reset();
			m_DeviceStatus = fault.empty() ? "Vulkan device fault" : fault;
			TN_ERROR("{}", m_DeviceStatus);
			return;
		}

		if (m_Device != nullptr && m_Device->IsAcquired())
			TN_INFO("{}", m_DeviceStatus);
		else
			TN_WARN("{}", m_DeviceStatus);
	}

	void RuntimeLayer::SubmitJob(void* data)
	{
		auto* layer = static_cast<RuntimeLayer*>(data);
		layer->m_PresentedValid = false;
		if (layer->m_Device == nullptr || layer->m_Renderer == nullptr || !layer->m_Device->IsAcquired())
			return;

		Window* window = Application::Get().GetWindow();
		if (window == nullptr || window->GetWidth() == 0 || window->GetHeight() == 0)
			return;

		const std::uint32_t width = window->GetWidth();
		const std::uint32_t height = window->GetHeight();
		const float aspect = static_cast<float>(width) / static_cast<float>(height);
		Camera camera;
		if (!MakePlayCamera(layer->m_Scene, aspect, camera))
			camera = DefaultSceneCamera(aspect);

		std::string worldError;
		const std::filesystem::path root =
			layer->m_ScenePath.empty() ? std::filesystem::path{} : layer->m_ScenePath.parent_path();
		const RenderWorld world = BuildSceneFrame(layer->m_Scene, layer->m_Meshes, layer->m_Environments, camera, width,
												  height, root, worldError);
		if (!worldError.empty())
			TN_WARN("{}", worldError);

		const RenderSubmission submission = layer->m_Renderer->Draw(world);
		if (submission.Gpu != GpuSubmitStatus::Submitted)
			return;

		const std::size_t byteCount = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4;
		std::vector<std::uint8_t> pixels(byteCount);
		std::string readError;
		if (!layer->m_Device->ReadPresentedImage(pixels.data(), width, height, readError))
		{
			TN_WARN("{}", readError.empty() ? "Vulkan frame readback failed" : readError);
			return;
		}

		layer->m_Presented = std::move(pixels);
		layer->m_PresentedWidth = width;
		layer->m_PresentedHeight = height;
		layer->m_PresentedValid = true;
	}

	void RuntimeLayer::Present()
	{
		Window* window = Application::Get().GetWindow();
		if (window == nullptr || window->GetWidth() == 0 || window->GetHeight() == 0)
			return;

		const std::uint32_t width = window->GetWidth();
		const std::uint32_t height = window->GetHeight();
		const float aspect = static_cast<float>(width) / static_cast<float>(height);
		Camera camera;
		if (!MakePlayCamera(m_Scene, aspect, camera))
			camera = DefaultSceneCamera(aspect);

		std::string worldError;
		const std::filesystem::path root = m_ScenePath.empty() ? std::filesystem::path{} : m_ScenePath.parent_path();
		const RenderWorld world =
			BuildSceneFrame(m_Scene, m_Meshes, m_Environments, camera, width, height, root, worldError);
		if (!worldError.empty())
			TN_WARN("{}", worldError);

		if (!m_DeviceAbandoned)
		{
			EnsureDevice();
			std::string fault;
			if (!FaultGuard::Run(&RuntimeLayer::SubmitJob, this, fault))
			{
				m_DeviceAbandoned = true;
				m_PresentedValid = false;
				m_Renderer.reset();
				m_Device.reset();
				m_DeviceStatus = fault.empty() ? "Vulkan frame fault" : fault;
				TN_ERROR("{}", m_DeviceStatus);
			}
		}

		if (m_PresentedValid && m_PresentedWidth == width && m_PresentedHeight == height)
		{
			window->PresentPixels(m_Presented.data(), width, height);
			return;
		}

		std::vector<std::uint8_t> pixels(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4);
		RasterizeScenePicture(world, pixels.data(), width, height);
		window->PresentPixels(pixels.data(), width, height);
	}

} // namespace Tension
