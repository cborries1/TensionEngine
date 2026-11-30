#pragma once

#include "Tension/Math/Math.h"

#include <cstdint>
#include <vector>

namespace Tension
{

	// CPU image. RGBA8 textures stay in encoded 8-bit channels.
	// RGB32 images are linear radiance, three floats per pixel, used for HDRIs and cubemaps.
	class Image
	{
	public:
		static Image AllocateRgba8(int width, int height);
		static Image AllocateRgb32(int width, int height);

		int Width() const
		{
			return m_Width;
		}
		int Height() const
		{
			return m_Height;
		}
		bool IsEmpty() const
		{
			return m_Width <= 0 || m_Height <= 0;
		}
		bool IsFloat() const
		{
			return m_Float;
		}

		const std::uint8_t* Rgba8() const;
		std::uint8_t* Rgba8();
		const float* Rgb32() const;
		float* Rgb32();

		void StoreRgba8(int x, int y, std::uint8_t red, std::uint8_t green, std::uint8_t blue, std::uint8_t alpha);
		void LoadRgba8(int x, int y, std::uint8_t& red, std::uint8_t& green, std::uint8_t& blue,
					   std::uint8_t& alpha) const;
		void StoreRgb32(int x, int y, Vector3 color);
		Vector3 LoadRgb32(int x, int y) const;

		// u and v are in [0, 1]. The caller wraps or clamps them first.
		Vector4 SampleRgba8(float u, float v, bool linear) const;
		Vector3 SampleRgb32(float u, float v, bool linear) const;

	private:
		int Index(int x, int y) const;

		int m_Width = 0;
		int m_Height = 0;
		bool m_Float = false;
		std::vector<std::uint8_t> m_Rgba8;
		std::vector<float> m_Rgb32;
	};

} // namespace Tension
