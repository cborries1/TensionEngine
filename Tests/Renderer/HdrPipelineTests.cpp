#include <doctest/doctest.h>

#include "Tension/Renderer/HdrPipeline.h"

TEST_CASE("ACES tonemap is monotonic and stays in range")
{
	Tension::HdrPipeline pipeline;
	const Tension::Vector3 black = Tension::HdrPipeline::Tonemap(Tension::Vector3(0.0f), pipeline);
	const Tension::Vector3 mid = Tension::HdrPipeline::Tonemap(Tension::Vector3(1.0f), pipeline);
	const Tension::Vector3 bright = Tension::HdrPipeline::Tonemap(Tension::Vector3(10.0f), pipeline);

	CHECK(black.x == doctest::Approx(0.0f).epsilon(1.0e-6));
	CHECK(mid.x > black.x);
	CHECK(bright.x >= mid.x);
	CHECK(bright.x <= 1.0f);

	pipeline.Exposure = 0.0f;
	const Tension::Vector3 unexposed = Tension::HdrPipeline::Tonemap(Tension::Vector3(1.0f), pipeline);
	CHECK(unexposed.x == doctest::Approx(0.0f).epsilon(1.0e-6));

	pipeline.Exposure = 2.0f;
	const Tension::Vector3 exposed = Tension::HdrPipeline::Tonemap(Tension::Vector3(1.0f), pipeline);
	pipeline.Exposure = 1.0f;
	const Tension::Vector3 unit = Tension::HdrPipeline::Tonemap(Tension::Vector3(1.0f), pipeline);
	CHECK(exposed.x > unit.x);
}

TEST_CASE("sRGB encoding matches the IEC curve")
{
	const Tension::Vector3 encoded = Tension::HdrPipeline::EncodeSrgb(Tension::Vector3(0.5f));
	CHECK(encoded.x == doctest::Approx(0.735356983f).epsilon(1.0e-5));
	CHECK(Tension::HdrPipeline::EncodeSrgb(Tension::Vector3(0.0f)).x == doctest::Approx(0.0f).epsilon(1.0e-6));
	CHECK(Tension::HdrPipeline::EncodeSrgb(Tension::Vector3(1.0f)).x == doctest::Approx(1.0f).epsilon(1.0e-6));
}

TEST_CASE("Presented HDR color is sRGB and stays in range")
{
	Tension::HdrPipeline pipeline;
	const Tension::Vector3 presented = Tension::HdrPipeline::Present(Tension::Vector3(1.0f, 0.0f, 0.0f), pipeline);
	CHECK(presented.x > 0.0f);
	CHECK(presented.x <= 1.0f);
	CHECK(presented.y == doctest::Approx(0.0f).epsilon(1.0e-6));
}
