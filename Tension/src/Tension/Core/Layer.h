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

		const std::string& GetName() const
		{
			return m_Name;
		}

	protected:
		std::string m_Name;
	};

} // namespace Tension
