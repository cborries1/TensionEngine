#pragma once

#include "Tension/Core/Application.h"

namespace Tension
{

	class RuntimeApplication : public Application
	{
	public:
		explicit RuntimeApplication(const ApplicationSpec& spec);
	};

} // namespace Tension
