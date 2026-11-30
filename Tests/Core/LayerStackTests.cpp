#include <doctest/doctest.h>

#include "Tension/Core/LayerStack.h"

namespace
{

	class ProbeLayer : public Tension::Layer
	{
	public:
		ProbeLayer(std::string name, int* attaches, int* detaches)
			: Layer(std::move(name)), m_Attaches(attaches), m_Detaches(detaches)
		{
		}

		void OnAttach() override
		{
			++(*m_Attaches);
		}
		void OnDetach() override
		{
			++(*m_Detaches);
		}

	private:
		int* m_Attaches = nullptr;
		int* m_Detaches = nullptr;
	};

	std::string NameAt(const Tension::LayerStack& stack, std::size_t index)
	{
		return stack.GetLayer(index)->GetName();
	}

} // namespace

TEST_CASE("Layer stack keeps overlays above layers")
{
	int attaches = 0;
	int detaches = 0;
	Tension::LayerStack stack;

	stack.PushLayer(std::make_unique<ProbeLayer>("World", &attaches, &detaches));
	stack.PushLayer(std::make_unique<ProbeLayer>("Gameplay", &attaches, &detaches));
	stack.PushOverlay(std::make_unique<ProbeLayer>("Gizmo", &attaches, &detaches));

	REQUIRE(stack.GetCount() == 3);
	CHECK(NameAt(stack, 0) == "World");
	CHECK(NameAt(stack, 1) == "Gameplay");
	CHECK(NameAt(stack, 2) == "Gizmo");
	CHECK(attaches == 3);
	CHECK(detaches == 0);

	std::unique_ptr<Tension::Layer> removed = stack.PopLayer(stack.GetLayer(0));
	REQUIRE(removed != nullptr);
	CHECK(removed->GetName() == "World");
	CHECK(stack.GetCount() == 2);
	CHECK(NameAt(stack, 0) == "Gameplay");
	CHECK(NameAt(stack, 1) == "Gizmo");
	CHECK(detaches == 1);

	CHECK(stack.PopOverlay(removed.get()) == nullptr);
	removed.reset();
	CHECK(detaches == 1);
}

TEST_CASE("Layer stack detaches remaining layers once")
{
	int attaches = 0;
	int detaches = 0;

	{
		Tension::LayerStack stack;
		stack.PushLayer(std::make_unique<ProbeLayer>("World", &attaches, &detaches));
		stack.PushOverlay(std::make_unique<ProbeLayer>("Gizmo", &attaches, &detaches));
		CHECK(attaches == 2);
	}

	CHECK(detaches == 2);
}

TEST_CASE("Pop rejects a layer that is not in that partition")
{
	int attaches = 0;
	int detaches = 0;
	Tension::LayerStack stack;
	stack.PushLayer(std::make_unique<ProbeLayer>("World", &attaches, &detaches));
	stack.PushOverlay(std::make_unique<ProbeLayer>("Gizmo", &attaches, &detaches));

	CHECK(stack.PopOverlay(stack.GetLayer(0)) == nullptr);
	CHECK(stack.PopLayer(stack.GetLayer(1)) == nullptr);
	CHECK(stack.GetCount() == 2);
	CHECK(detaches == 0);
}
