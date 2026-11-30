#include "Tension/Renderer/Image.h"

#include "Tension/Core/Assert.h"

#include <cmath>

namespace Tension
{

	namespace
	{

		int FloorPixel(float unit, int extent)
		{
			const float scaled = unit * static_cast<float>(extent) - 0.5f;
			const int pixel = static_cast<int>(std::floor(scaled));
			if (pixel < 0)
				return 0;
			if (pixel >= extent)
				return extent - 1;
			return pixel;
		}

		float PixelFraction(float unit, int extent)
		{
			const float scaled = unit * static_cast<float>(extent) - 0.5f;
			return scaled - std::floor(scaled);
		}

	} // namespace

	Image Image::AllocateRgba8(int width, int height)
	{
		TN_CORE_ASSERT(width > 0 && height > 0, "An image needs a positive size");

		Image image;
		image.m_Width = width;
		image.m_Height = height;
		image.m_Float = false;
		image.m_Rgba8.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u, 0);
		return image;
	}

	Image Image::AllocateRgb32(int width, int height)
	{
		TN_CORE_ASSERT(width > 0 && height > 0, "An image needs a positive size");

		Image image;
		image.m_Width = width;
		image.m_Height = height;
		image.m_Float = true;
		image.m_Rgb32.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 3u, 0.0f);
		return image;
	}

	int Image::Index(int x, int y) const
	{
		TN_CORE_ASSERT(x >= 0 && y >= 0 && x < m_Width && y < m_Height, "Pixel is outside the image");
		return y * m_Width + x;
	}

	const std::uint8_t* Image::Rgba8() const
	{
		TN_CORE_ASSERT(!m_Float, "RGBA8 pixels are not stored on a float image");
		return m_Rgba8.data();
	}

	std::uint8_t* Image::Rgba8()
	{
		TN_CORE_ASSERT(!m_Float, "RGBA8 pixels are not stored on a float image");
		return m_Rgba8.data();
	}

	const float* Image::Rgb32() const
	{
		TN_CORE_ASSERT(m_Float, "RGB32 pixels are not stored on an 8-bit image");
		return m_Rgb32.data();
	}

	float* Image::Rgb32()
	{
		TN_CORE_ASSERT(m_Float, "RGB32 pixels are not stored on an 8-bit image");
		return m_Rgb32.data();
	}

	void Image::StoreRgba8(int x, int y, std::uint8_t red, std::uint8_t green, std::uint8_t blue, std::uint8_t alpha)
	{
		std::uint8_t* pixel = m_Rgba8.data() + static_cast<std::size_t>(Index(x, y)) * 4u;
		pixel[0] = red;
		pixel[1] = green;
		pixel[2] = blue;
		pixel[3] = alpha;
	}

	void Image::LoadRgba8(int x, int y, std::uint8_t& red, std::uint8_t& green, std::uint8_t& blue,
						  std::uint8_t& alpha) const
	{
		const std::uint8_t* pixel = m_Rgba8.data() + static_cast<std::size_t>(Index(x, y)) * 4u;
		red = pixel[0];
		green = pixel[1];
		blue = pixel[2];
		alpha = pixel[3];
	}

	void Image::StoreRgb32(int x, int y, Vector3 color)
	{
		float* pixel = m_Rgb32.data() + static_cast<std::size_t>(Index(x, y)) * 3u;
		pixel[0] = color.x;
		pixel[1] = color.y;
		pixel[2] = color.z;
	}

	Vector3 Image::LoadRgb32(int x, int y) const
	{
		const float* pixel = m_Rgb32.data() + static_cast<std::size_t>(Index(x, y)) * 3u;
		return Vector3(pixel[0], pixel[1], pixel[2]);
	}

	Vector4 Image::SampleRgba8(float u, float v, bool linear) const
	{
		TN_CORE_ASSERT(!m_Float, "RGBA8 sampling requires an 8-bit image");

		const int x0 = FloorPixel(u, m_Width);
		const int y0 = FloorPixel(v, m_Height);
		std::uint8_t r0 = 0;
		std::uint8_t g0 = 0;
		std::uint8_t b0 = 0;
		std::uint8_t a0 = 0;
		LoadRgba8(x0, y0, r0, g0, b0, a0);
		if (!linear)
			return Vector4(r0, g0, b0, a0) / 255.0f;

		const int x1 = x0 + 1 < m_Width ? x0 + 1 : x0;
		const int y1 = y0 + 1 < m_Height ? y0 + 1 : y0;
		std::uint8_t r1 = 0;
		std::uint8_t g1 = 0;
		std::uint8_t b1 = 0;
		std::uint8_t a1 = 0;
		std::uint8_t r2 = 0;
		std::uint8_t g2 = 0;
		std::uint8_t b2 = 0;
		std::uint8_t a2 = 0;
		std::uint8_t r3 = 0;
		std::uint8_t g3 = 0;
		std::uint8_t b3 = 0;
		std::uint8_t a3 = 0;
		LoadRgba8(x1, y0, r1, g1, b1, a1);
		LoadRgba8(x0, y1, r2, g2, b2, a2);
		LoadRgba8(x1, y1, r3, g3, b3, a3);

		const float tx = PixelFraction(u, m_Width);
		const float ty = PixelFraction(v, m_Height);
		const Vector4 row0 = glm::mix(Vector4(r0, g0, b0, a0), Vector4(r1, g1, b1, a1), tx);
		const Vector4 row1 = glm::mix(Vector4(r2, g2, b2, a2), Vector4(r3, g3, b3, a3), tx);
		return glm::mix(row0, row1, ty) / 255.0f;
	}

	Vector3 Image::SampleRgb32(float u, float v, bool linear) const
	{
		TN_CORE_ASSERT(m_Float, "RGB32 sampling requires a float image");

		const int x0 = FloorPixel(u, m_Width);
		const int y0 = FloorPixel(v, m_Height);
		const Vector3 c0 = LoadRgb32(x0, y0);
		if (!linear)
			return c0;

		const int x1 = x0 + 1 < m_Width ? x0 + 1 : x0;
		const int y1 = y0 + 1 < m_Height ? y0 + 1 : y0;
		const float tx = PixelFraction(u, m_Width);
		const float ty = PixelFraction(v, m_Height);
		const Vector3 row0 = glm::mix(c0, LoadRgb32(x1, y0), tx);
		const Vector3 row1 = glm::mix(LoadRgb32(x0, y1), LoadRgb32(x1, y1), tx);
		return glm::mix(row0, row1, ty);
	}

} // namespace Tension
