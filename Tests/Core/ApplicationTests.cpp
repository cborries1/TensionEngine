#include <doctest/doctest.h>

#include "Tension/Core/Application.h"

namespace
{

	class CountingLayer : public Tension::Layer
	{
	public:
		int UpdateCount = 0;

		CountingLayer() : Layer("Count") {}

		void OnUpdate(Tension::Timestep timestep) override
		{
			CHECK(timestep.GetSeconds() >= 0.0f);
			++UpdateCount;
		}
	};

} // namespace

TEST_CASE("Headless application updates layers without a window")
{
	Tension::ApplicationSpec spec;
	spec.Name = "Headless Test";
	spec.Headless = true;
	spec.MaxFrames = 3;

	Tension::Application application(spec);
	auto layer = std::make_unique<CountingLayer>();
	CountingLayer* counter = layer.get();
	application.PushLayer(std::move(layer));

	application.Run();

	CHECK(application.GetWindow() == nullptr);
	CHECK(counter->UpdateCount == 3);
	CHECK(application.GetFrameIndex() == 3);
}

TEST_CASE("A layer can close the application early")
{
	class ClosingLayer : public Tension::Layer
	{
	public:
		int UpdateCount = 0;

		ClosingLayer() : Layer("Close") {}

		void OnUpdate(Tension::Timestep) override
		{
			++UpdateCount;
			Tension::Application::Get().Close();
		}
	};

	Tension::ApplicationSpec spec;
	spec.Name = "Close Test";
	spec.Headless = true;
	spec.MaxFrames = 10;

	Tension::Application application(spec);
	auto layer = std::make_unique<ClosingLayer>();
	ClosingLayer* closing = layer.get();
	application.PushLayer(std::move(layer));
	application.Run();

	CHECK(closing->UpdateCount == 1);
	CHECK(application.GetFrameIndex() == 1);
}
