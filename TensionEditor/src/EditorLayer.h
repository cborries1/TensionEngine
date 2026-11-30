#pragma once

#include "Tension/Core/Layer.h"

namespace Tension::Editor
{

	class EditorLayer : public Layer
	{
	public:
		EditorLayer();

		void OnAttach() override;
	};

} // namespace Tension::Editor
