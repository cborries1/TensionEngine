#pragma once

#include "Tension/Audio/AudioDevice.h"
#include "Tension/Audio/SoundLibrary.h"
#include "Tension/Core/Layer.h"
#include "Tension/Renderer/EnvironmentLibrary.h"
#include "Tension/Renderer/MeshLibrary.h"
#include "Tension/Scene/Scene.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace Tension
{

	// Plays a scene. There is no editor command surface and no gizmo.
	// An empty path leaves the scene empty so a host with no game still exits.
	class RuntimeLayer : public Layer
	{
	public:
		explicit RuntimeLayer(std::filesystem::path scenePath);
		~RuntimeLayer() override;

		void OnUpdate(Timestep timestep) override;

		const Scene& GetScene() const
		{
			return m_Scene;
		}
		const std::string& GetLastError() const
		{
			return m_LastError;
		}

	private:
		void Present();
		void EnsureDevice();
		static void AcquireJob(void* data);
		static void SubmitJob(void* data);

		Scene m_Scene;
		MeshLibrary m_Meshes;
		EnvironmentLibrary m_Environments;
		SoundLibrary m_Sounds;
		AudioDevice m_Audio;
		bool m_SoundStarted = false;
		std::filesystem::path m_ScenePath;
		std::string m_LastError;
		std::string m_DeviceStatus = "Vulkan device has not been queried";
		std::unique_ptr<class GraphicsDevice> m_Device;
		std::unique_ptr<class Renderer> m_Renderer;
		std::vector<std::uint8_t> m_Presented;
		std::uint32_t m_PresentedWidth = 0;
		std::uint32_t m_PresentedHeight = 0;
		bool m_PresentedValid = false;
		bool m_Started = false;
		bool m_Loaded = false;
		bool m_AcquireAttempted = false;
		bool m_DeviceAbandoned = false;
	};

} // namespace Tension
