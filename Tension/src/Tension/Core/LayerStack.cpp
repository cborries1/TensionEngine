#include "Tension/Core/LayerStack.h"

#include "Tension/Core/Assert.h"

#include <algorithm>
#include <utility>

namespace Tension
{

	LayerStack::~LayerStack()
	{
		Clear();
	}

	void LayerStack::PushLayer(std::unique_ptr<Layer> layer)
	{
		if (layer == nullptr)
			Assert::Fail("LayerStack::PushLayer", __FILE__, __LINE__, "Cannot push a null layer");

		Layer* raw = layer.get();
		m_Layers.insert(m_Layers.begin() + static_cast<std::ptrdiff_t>(m_LayerInsertIndex), std::move(layer));
		++m_LayerInsertIndex;
		raw->OnAttach();
	}

	void LayerStack::PushOverlay(std::unique_ptr<Layer> overlay)
	{
		if (overlay == nullptr)
			Assert::Fail("LayerStack::PushOverlay", __FILE__, __LINE__, "Cannot push a null overlay");

		Layer* raw = overlay.get();
		m_Layers.push_back(std::move(overlay));
		raw->OnAttach();
	}

	std::unique_ptr<Layer> LayerStack::PopLayer(Layer* layer)
	{
		const auto end = m_Layers.begin() + static_cast<std::ptrdiff_t>(m_LayerInsertIndex);
		const auto found = std::find_if(m_Layers.begin(), end,
										[layer](const std::unique_ptr<Layer>& entry) { return entry.get() == layer; });
		if (found == end)
			return nullptr;

		std::unique_ptr<Layer> removed = std::move(*found);
		m_Layers.erase(found);
		--m_LayerInsertIndex;
		removed->OnDetach();
		return removed;
	}

	std::unique_ptr<Layer> LayerStack::PopOverlay(Layer* layer)
	{
		const auto begin = m_Layers.begin() + static_cast<std::ptrdiff_t>(m_LayerInsertIndex);
		const auto found = std::find_if(begin, m_Layers.end(),
										[layer](const std::unique_ptr<Layer>& entry) { return entry.get() == layer; });
		if (found == m_Layers.end())
			return nullptr;

		std::unique_ptr<Layer> removed = std::move(*found);
		m_Layers.erase(found);
		removed->OnDetach();
		return removed;
	}

	void LayerStack::Clear()
	{
		for (auto it = m_Layers.rbegin(); it != m_Layers.rend(); ++it)
			(*it)->OnDetach();

		m_Layers.clear();
		m_LayerInsertIndex = 0;
	}

	Layer* LayerStack::GetLayer(std::size_t index) const
	{
		TN_CORE_ASSERT(index < m_Layers.size(), "Layer index {} is out of range", index);
		if (index >= m_Layers.size())
			return nullptr;

		return m_Layers[index].get();
	}

} // namespace Tension
