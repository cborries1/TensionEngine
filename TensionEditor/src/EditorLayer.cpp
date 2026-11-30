#include "EditorLayer.h"

#include "Tension/Core/Log.h"

namespace Tension::Editor
{

	EditorLayer::EditorLayer() : Layer("Editor") {}

	void EditorLayer::OnAttach()
	{
		TN_INFO("Editor layer attached");
	}

} // namespace Tension::Editor
