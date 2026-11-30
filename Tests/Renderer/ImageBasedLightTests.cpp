#include <doctest/doctest.h>

#include "Tension/Renderer/ImageBasedLight.h"
#include "Tension/Renderer/ImageDecoder.h"
#include "Tension/Renderer/PbrBrdf.h"

#include <cmath>
#include <vector>

namespace
{

	Tension::IblSettings TinySettings()
	{
		Tension::IblSettings settings;
		settings.EnvironmentFaceSize = 4;
		settings.IrradianceFaceSize = 4;
		settings.SpecularFaceSize = 4;
		settings.SpecularMipCount = 2;
		settings.IrradianceSampleCount = 16;
		settings.SpecularSampleCount = 16;
		settings.BrdfLutSize = 4;
		settings.BrdfSampleCount = 16;
		return settings;
	}

	Tension::Image ConstantHdr(Tension::Vector3 color)
	{
		Tension::Image image = Tension::Image::AllocateRgb32(4, 2);
		for (int y = 0; y < image.Height(); ++y)
		{
			for (int x = 0; x < image.Width(); ++x)
				image.StoreRgb32(x, y, color);
		}
		return image;
	}

} // namespace

TEST_CASE("Radiance RGBE images decode to linear color")
{
	const char header[] = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 1 +X 1\n";
	std::vector<std::uint8_t> bytes(header, header + sizeof(header) - 1);
	const float maxChannel = 1.0f;
	int exponent = 0;
	const float mantissa = std::frexp(maxChannel, &exponent) * 256.0f / maxChannel;
	bytes.push_back(static_cast<std::uint8_t>(1.0f * mantissa));
	bytes.push_back(static_cast<std::uint8_t>(0.0f));
	bytes.push_back(static_cast<std::uint8_t>(0.0f));
	bytes.push_back(static_cast<std::uint8_t>(exponent + 128));

	std::string error;
	const Tension::Image image = Tension::ImageDecoder::Decode(bytes.data(), bytes.size(), error);
	REQUIRE(error.empty());
	REQUIRE(image.IsFloat());
	const Tension::Vector3 color = image.LoadRgb32(0, 0);
	CHECK(color.x == doctest::Approx(1.0f).epsilon(0.02));
	CHECK(color.y == doctest::Approx(0.0f).epsilon(0.02));
	CHECK(color.z == doctest::Approx(0.0f).epsilon(0.02));
}

TEST_CASE("Constant HDR environment bakes to the same irradiance")
{
	const Tension::Vector3 color(0.4f, 0.5f, 0.6f);
	std::string error;
	const Tension::ImageBasedLight light = Tension::ImageBasedLight::Bake(ConstantHdr(color), TinySettings(), error);
	REQUIRE(error.empty());
	const Tension::Vector3 irradiance = light.SampleIrradiance(Tension::Vector3(0.2f, 0.9f, -0.3f));
	CHECK(irradiance.x == doctest::Approx(color.x).epsilon(0.02));
	CHECK(irradiance.y == doctest::Approx(color.y).epsilon(0.02));
	CHECK(irradiance.z == doctest::Approx(color.z).epsilon(0.02));
	const Tension::Vector3 mirror = light.SampleSpecular(Tension::Vector3(1.0f, 0.0f, 0.0f), 0.0f);
	CHECK(mirror.x == doctest::Approx(color.x).epsilon(0.05));
	const Tension::Vector2 brdf = light.SampleBrdf(1.0f, 0.0f);
	CHECK(brdf.x == doctest::Approx(1.0f).epsilon(1.0e-4));
	CHECK(brdf.y == doctest::Approx(0.0f).epsilon(1.0e-4));
}

TEST_CASE("Equirectangular peak lights the matching cube face")
{
	Tension::Image image = Tension::Image::AllocateRgb32(8, 4);
	for (int y = 0; y < image.Height(); ++y)
	{
		for (int x = 0; x < image.Width(); ++x)
		{
			const float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(image.Width());
			const bool positiveX = u > 0.25f && u < 0.75f;
			image.StoreRgb32(x, y, positiveX ? Tension::Vector3(4.0f, 1.0f, 0.2f) : Tension::Vector3(0.0f));
		}
	}

	std::string error;
	const Tension::ImageBasedLight light = Tension::ImageBasedLight::Bake(image, TinySettings(), error);
	REQUIRE(error.empty());
	const Tension::Vector3 positive = light.SampleEnvironment(Tension::Vector3(1.0f, 0.0f, 0.0f));
	const Tension::Vector3 negative = light.SampleEnvironment(Tension::Vector3(-1.0f, 0.0f, 0.0f));
	CHECK(positive.x > negative.x + 1.0f);
	const Tension::Vector3 roughPositive = light.SampleSpecular(Tension::Vector3(1.0f, 0.0f, 0.0f), 1.0f);
	const Tension::Vector3 sharpPositive = light.SampleSpecular(Tension::Vector3(1.0f, 0.0f, 0.0f), 0.0f);
	CHECK(sharpPositive.x > roughPositive.x);
}

TEST_CASE("IBL settings reject an empty bake")
{
	std::string error;
	Tension::IblSettings settings = TinySettings();
	settings.EnvironmentFaceSize = 0;
	const Tension::ImageBasedLight light =
		Tension::ImageBasedLight::Bake(ConstantHdr(Tension::Vector3(1.0f)), settings, error);
	CHECK_FALSE(error.empty());
	CHECK_FALSE(light.IsValid());
	CHECK(Tension::IblSettings{}.Validate().empty());
}
