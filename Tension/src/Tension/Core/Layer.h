#pragma once

#include "Tension/Core/Timestep.h"

#include <string>

namespace Tension
{

	class Layer
	{
	public:
		explicit Layer(std::string name);
		virtual ~Layer();

		virtual void OnAttach() {}
		virtual void OnDetach() {}
		virtual void OnUpdate(Timestep timestep)
		{
			(void)timestep;
		}
		// Called after every layer's OnUpdate, inside the Dear ImGui frame. Not called when headless
		// or when the frame cannot be presented (for example, while the window is minimized).
		virtual void OnImGuiRender() {}
		// Called when the user closes the window. Return false to keep the application running.
		virtual bool OnCloseRequested()
		{
			return true;
		}

		const std::string& GetName() const
		{
			return m_Name;
		}

	protected:
		std::string m_Name;
	};

} // namespace Tension
