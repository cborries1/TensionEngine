#include "RuntimeLayer.h"

#include "Tension/Core/Application.h"
#include "Tension/Core/Log.h"
#include "Tension/Scene/SceneDocument.h"

namespace Tension
{

	RuntimeLayer::RuntimeLayer(std::filesystem::path scenePath) : Layer("Runtime"), m_ScenePath(std::move(scenePath)) {}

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
	}

} // namespace Tension
