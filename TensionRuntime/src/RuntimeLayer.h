#pragma once

#include "Tension/Core/Layer.h"
#include "Tension/Scene/Scene.h"

#include <filesystem>
#include <string>

namespace Tension
{

	// Plays a scene. There is no editor command surface and no gizmo.
	// An empty path leaves the scene empty so a host with no game still exits.
	class RuntimeLayer : public Layer
	{
	public:
		explicit RuntimeLayer(std::filesystem::path scenePath);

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
		Scene m_Scene;
		std::filesystem::path m_ScenePath;
		std::string m_LastError;
		bool m_Started = false;
		bool m_Loaded = false;
	};

} // namespace Tension
