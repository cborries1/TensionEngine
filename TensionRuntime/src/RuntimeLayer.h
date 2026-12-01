#pragma once

#include "Tension/Audio/AudioDevice.h"
#include "Tension/Audio/SoundLibrary.h"
#include "Tension/Core/Layer.h"
#include "Tension/Renderer/EnvironmentLibrary.h"
#include "Tension/Renderer/MeshLibrary.h"
#include "Tension/Renderer/TextureLibrary.h"
#include "Tension/Scene/Scene.h"

#include <filesystem>
#include <memory>
#include <string>

namespace Tension
{

	class SceneRenderer;

	// Plays a scene: scripts, physics, rendering, in-game text, and sound. There is no editor.
	// A script can load another scene with Tension.LoadScene and end the game with Tension.Quit.
	// F11 or Alt+Enter toggles fullscreen. An empty path leaves the scene empty.
	class RuntimeLayer : public Layer
	{
	public:
		explicit RuntimeLayer(std::filesystem::path scenePath);
		~RuntimeLayer() override;

		void OnUpdate(Timestep timestep) override;
		void OnImGuiRender() override;

		const Scene& GetScene() const
		{
			return m_Scene;
		}
		const std::string& GetLastError() const
		{
			return m_LastError;
		}

	private:
		bool LoadScene(const std::filesystem::path& path);
		void StartSounds();
		void PlayRequestedSounds();

		Scene m_Scene;
		MeshLibrary m_Meshes;
		TextureLibrary m_Textures;
		EnvironmentLibrary m_Environments;
		SoundLibrary m_Sounds;
		AudioDevice m_Audio;
		std::unique_ptr<SceneRenderer> m_Renderer;
		std::filesystem::path m_ScenePath;
		std::filesystem::path m_AssetRoot;
		std::string m_LastError;
		std::string m_LoggedRenderError;
		bool m_Started = false;
		bool m_Loaded = false;
		bool m_SoundsStarted = false;
		bool m_RendererFailed = false;
	};

} // namespace Tension
