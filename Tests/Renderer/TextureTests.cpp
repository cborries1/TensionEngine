#include <doctest/doctest.h>

#include "Tension/Renderer/Texture.h"

TEST_CASE("Texture mip chain box-filters the base image")
{
	Tension::Image image = Tension::Image::AllocateRgba8(2, 2);
	image.StoreRgba8(0, 0, 255, 0, 0, 255);
	image.StoreRgba8(1, 0, 0, 255, 0, 255);
	image.StoreRgba8(0, 1, 0, 0, 255, 255);
	image.StoreRgba8(1, 1, 255, 255, 255, 255);

	const Tension::Texture texture = Tension::Texture::FromImage(std::move(image), {}, "colors");

	REQUIRE(texture.Mips.size() == 2);
	std::uint8_t red = 0;
	std::uint8_t green = 0;
	std::uint8_t blue = 0;
	std::uint8_t alpha = 0;
	texture.Mips[1].LoadRgba8(0, 0, red, green, blue, alpha);
	CHECK(red == 127);
	CHECK(green == 127);
	CHECK(blue == 127);
	CHECK(alpha == 255);
}

TEST_CASE("Texture coordinates wrap, clamp, and mirror")
{
	CHECK(Tension::WrapTextureCoordinate(1.25f, Tension::TextureWrap::Repeat) == doctest::Approx(0.25f));
	CHECK(Tension::WrapTextureCoordinate(-0.25f, Tension::TextureWrap::Repeat) == doctest::Approx(0.75f));
	CHECK(Tension::WrapTextureCoordinate(1.25f, Tension::TextureWrap::ClampToEdge) == doctest::Approx(1.0f));
	CHECK(Tension::WrapTextureCoordinate(1.25f, Tension::TextureWrap::MirroredRepeat) == doctest::Approx(0.75f));
}
