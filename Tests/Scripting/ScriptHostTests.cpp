#include <doctest/doctest.h>

#include "Tension/Scripting/ScriptHost.h"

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
