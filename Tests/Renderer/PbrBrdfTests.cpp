#include <doctest/doctest.h>

#include "Tension/Renderer/ImageBasedLight.h"
#include "Tension/Renderer/PbrBrdf.h"

namespace
{

	Tension::ImageBasedLight WhiteEnvironment()
	{
		Tension::Image image = Tension::Image::AllocateRgb32(2, 1);
		image.StoreRgb32(0, 0, Tension::Vector3(1.0f));
		image.StoreRgb32(1, 0, Tension::Vector3(1.0f));
		Tension::IblSettings settings;
		settings.EnvironmentFaceSize = 2;
		settings.IrradianceFaceSize = 2;
		settings.SpecularFaceSize = 2;
		settings.SpecularMipCount = 1;
		settings.IrradianceSampleCount = 4;
		settings.SpecularSampleCount = 4;
		settings.BrdfLutSize = 4;
		settings.BrdfSampleCount = 8;
		std::string error;
		return Tension::ImageBasedLight::Bake(image, settings, error);
	}

} // namespace

TEST_CASE("Backfacing and shadowed direct light leave emission only")
{
	Tension::PbrMaterial material;
	material.BaseColorFactor = Tension::Vector4(0.8f, 0.2f, 0.1f, 1.0f);
	material.MetallicFactor = 0.0f;
	material.RoughnessFactor = 1.0f;
	material.EmissiveFactor = Tension::Vector3(0.3f, 0.0f, 0.0f);
	const Tension::DirectionalLight light{Tension::Vector3(0.0f, -1.0f, 0.0f), Tension::Vector3(1.0f), 1.0f};
	const Tension::PbrShade shaded = Tension::PbrBrdf::Shade(material, nullptr, {}, Tension::Vector3(0.0f, 1.0f, 0.0f),
															 Tension::Vector3(0.0f, 1.0f, 0.0f), light, 0.0f, nullptr);

	CHECK(shaded.Direct.x == doctest::Approx(0.3f).epsilon(1.0e-4));
	CHECK(shaded.Direct.y == doctest::Approx(0.0f).epsilon(1.0e-4));
	CHECK(shaded.Indirect.x == doctest::Approx(0.0f).epsilon(1.0e-4));
}

TEST_CASE("Dielectric diffuse uses albedo and metallic diffuse is zero")
{
	const Tension::ImageBasedLight environment = WhiteEnvironment();
	REQUIRE(environment.IsValid());

	Tension::PbrMaterial dielectric;
	dielectric.BaseColorFactor = Tension::Vector4(1.0f, 0.0f, 0.0f, 1.0f);
	dielectric.MetallicFactor = 0.0f;
	dielectric.RoughnessFactor = 1.0f;
	Tension::PbrMaterial metal = dielectric;
	metal.MetallicFactor = 1.0f;

	const Tension::DirectionalLight light{Tension::Vector3(0.0f, -1.0f, 0.0f), Tension::Vector3(1.0f), 1.0f};
	const Tension::Vector3 normal(0.0f, 1.0f, 0.0f);
	const Tension::Vector3 view(0.0f, 1.0f, 0.0f);
	const Tension::PbrShade dielectricShade =
		Tension::PbrBrdf::Shade(dielectric, nullptr, {}, normal, view, light, 1.0f, &environment);
	const Tension::PbrShade metalShade =
		Tension::PbrBrdf::Shade(metal, nullptr, {}, normal, view, light, 1.0f, &environment);

	const float diffuseLowerBound = (1.0f - 0.04f) / Tension::Pi;
	CHECK(dielectricShade.Direct.x > diffuseLowerBound);
	CHECK(dielectricShade.Direct.x > dielectricShade.Direct.y + 0.1f);
	CHECK(metalShade.Direct.x > metalShade.Direct.y);
	CHECK(dielectricShade.Indirect.x > dielectricShade.Indirect.y);
	CHECK(metalShade.Indirect.x > metalShade.Indirect.y);
}

TEST_CASE("Unlit materials return base color and ignore the environment")
{
	const Tension::ImageBasedLight environment = WhiteEnvironment();
	Tension::PbrMaterial material;
	material.Unlit = true;
	material.BaseColorFactor = Tension::Vector4(0.2f, 0.4f, 0.6f, 0.5f);
	material.Alpha = Tension::AlphaMode::Mask;
	material.AlphaCutoff = 0.5f;
	const Tension::DirectionalLight light{Tension::Vector3(0.0f, -1.0f, 0.0f), Tension::Vector3(1.0f), 4.0f};
	const Tension::PbrShade shade =
		Tension::PbrBrdf::Shade(material, nullptr, {}, Tension::Vector3(0.0f, 1.0f, 0.0f),
								Tension::Vector3(0.0f, 1.0f, 0.0f), light, 1.0f, &environment);

	CHECK(shade.Direct.x == doctest::Approx(0.2f).epsilon(1.0e-4));
	CHECK(shade.Direct.y == doctest::Approx(0.4f).epsilon(1.0e-4));
	CHECK(shade.Direct.z == doctest::Approx(0.6f).epsilon(1.0e-4));
	CHECK(shade.Indirect.x == doctest::Approx(0.0f).epsilon(1.0e-4));
	CHECK(shade.Alpha == doctest::Approx(0.5f).epsilon(1.0e-4));
	CHECK_FALSE(Tension::PbrBrdf::PassesAlphaMask(material, 0.25f));
}

TEST_CASE("A light below the surface does not add direct illumination")
{
	Tension::PbrMaterial material;
	material.MetallicFactor = 0.0f;
	material.RoughnessFactor = 0.5f;
	const Tension::DirectionalLight light{Tension::Vector3(0.0f, 1.0f, 0.0f), Tension::Vector3(1.0f), 1.0f};
	const Tension::PbrShade shade = Tension::PbrBrdf::Shade(material, nullptr, {}, Tension::Vector3(0.0f, 1.0f, 0.0f),
															Tension::Vector3(0.0f, 1.0f, 0.0f), light, 1.0f, nullptr);
	CHECK(shade.Direct.x == doctest::Approx(0.0f).epsilon(1.0e-5));
}
