#pragma once

#include "Tension/Core/Layer.h"

#include <cstddef>
#include <memory>
#include <vector>

namespace Tension
{

	class LayerStack
	{
	public:
		LayerStack() = default;
		~LayerStack();

		void PushLayer(std::unique_ptr<Layer> layer);
		void PushOverlay(std::unique_ptr<Layer> overlay);
		std::unique_ptr<Layer> PopLayer(Layer* layer);
		std::unique_ptr<Layer> PopOverlay(Layer* layer);
		void Clear();

		std::size_t GetCount() const
		{
			return m_Layers.size();
		}
		Layer* GetLayer(std::size_t index) const;

	private:
		std::vector<std::unique_ptr<Layer>> m_Layers;
		std::size_t m_LayerInsertIndex = 0;
	};

} // namespace Tension
