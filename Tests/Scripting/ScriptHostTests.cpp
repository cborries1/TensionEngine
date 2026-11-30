#include <doctest/doctest.h>

#include "Tension/Scripting/ScriptHost.h"

#include <string>

TEST_CASE("Script host evaluates a numeric Lua chunk")
{
	Tension::ScriptHost host;
	const std::optional<double> value = host.EvaluateNumber("return 2 + 2");

	REQUIRE(value.has_value());
	CHECK(*value == doctest::Approx(4.0));
}

TEST_CASE("Script host evaluates the Lua math library")
{
	Tension::ScriptHost host;
	const std::optional<double> value = host.EvaluateNumber("return math.sqrt(9)");

	REQUIRE(value.has_value());
	CHECK(*value == doctest::Approx(3.0));
}

TEST_CASE("Script host rejects a chunk that does not return a number")
{
	Tension::ScriptHost host;

	CHECK_FALSE(host.EvaluateNumber("return 'text'").has_value());
	CHECK_FALSE(host.EvaluateNumber("return").has_value());
	CHECK_FALSE(host.EvaluateNumber("this is not lua").has_value());
}

TEST_CASE("Script host keeps script environments apart from each other")
{
	Tension::ScriptHost host;
	int added = 0;
	const Tension::ScriptBinding binding{"Add",
										 [](Tension::ScriptCall& call, void* userData)
										 {
											 int* total = static_cast<int*>(userData);
											 *total += static_cast<int>(call.GetNumber(0));
											 call.PushNumber(call.GetNumber(0) + 1.0);
										 },
										 &added};
	REQUIRE(host.BindNatives(std::span<const Tension::ScriptBinding>(&binding, 1)));

	const std::optional<std::uint64_t> first = host.LoadScript(R"(
		function OnCreate()
			marker = Tension.Add(4)
		end
	)");
	const std::optional<std::uint64_t> second = host.LoadScript(R"(
		function OnCreate()
			marker = 1
		end
		function OnUpdate(dt)
			marker = marker + dt
		end
	)");
	REQUIRE(first.has_value());
	REQUIRE(second.has_value());

	CHECK(host.Call(*first, "OnCreate"));
	CHECK(added == 4);
	const std::optional<double> marker = host.GetNumber(*first, "marker");
	REQUIRE(marker.has_value());
	CHECK(*marker == doctest::Approx(5.0));
	CHECK_FALSE(host.GetNumber(*second, "marker").has_value());

	CHECK(host.Call(*second, "OnCreate"));
	CHECK(host.Call(*second, "OnUpdate", 2.0));
	const std::optional<double> secondMarker = host.GetNumber(*second, "marker");
	REQUIRE(secondMarker.has_value());
	CHECK(*secondMarker == doctest::Approx(3.0));
	CHECK(host.GetNumber(*first, "marker").value() == doctest::Approx(5.0));
	CHECK(host.HasFunction(*first, "OnCreate"));
	CHECK_FALSE(host.HasFunction(*first, "OnUpdate"));
	CHECK(host.Call(*first, "OnUpdate"));

	const std::optional<double> stillNumeric = host.EvaluateNumber("return 7");
	REQUIRE(stillNumeric.has_value());
	CHECK(*stillNumeric == doctest::Approx(7.0));
}

TEST_CASE("Script host reports load and runtime errors")
{
	Tension::ScriptHost host;
	CHECK_FALSE(host.LoadScript("function OnCreate(").has_value());
	CHECK_FALSE(host.GetLastError().empty());

	const std::optional<std::uint64_t> script = host.LoadScript(R"(
		function OnCreate()
			error("boom")
		end
	)");
	REQUIRE(script.has_value());
	CHECK_FALSE(host.Call(*script, "OnCreate"));
	CHECK(host.GetLastError().find("boom") != std::string::npos);

	struct Nested
	{
		Tension::ScriptHost* Host = nullptr;
		std::uint64_t Child = 0;
	};
	Nested nested;
	nested.Host = &host;
	const Tension::ScriptBinding binding{"Nest",
										 [](Tension::ScriptCall& call, void* userData)
										 {
											 auto* state = static_cast<Nested*>(userData);
											 const std::optional<std::uint64_t> child =
												 state->Host->LoadScript("function OnCreate() marker = 7 end");
											 if (!child.has_value())
												 return;
											 state->Child = *child;
											 state->Host->Call(*child, "OnCreate");
											 const std::optional<double> marker =
												 state->Host->GetNumber(*child, "marker");
											 if (marker.has_value())
												 call.PushNumber(*marker);
										 },
										 &nested};
	REQUIRE(host.BindNatives(std::span<const Tension::ScriptBinding>(&binding, 1)));
	const std::optional<std::uint64_t> parent = host.LoadScript(R"(
		function OnCreate()
			marker = Tension.Nest()
		end
	)");
	REQUIRE(parent.has_value());
	CHECK(host.Call(*parent, "OnCreate"));
	REQUIRE(host.GetNumber(*parent, "marker").has_value());
	CHECK(*host.GetNumber(*parent, "marker") == doctest::Approx(7.0));
	CHECK(nested.Child != 0);
}
