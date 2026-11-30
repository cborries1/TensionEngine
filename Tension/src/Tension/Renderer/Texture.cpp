#include "Tension/Renderer/Texture.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace Tension
{

	namespace
	{

		int NextMipSize(int size)
		{
			const int reduced = size / 2;
			return reduced < 1 ? 1 : reduced;
		}

		Image DownsampleRgba8(const Image& source)
		{
			const int width = NextMipSize(source.Width());
			const int height = NextMipSize(source.Height());
			Image destination = Image::AllocateRgba8(width, height);

			for (int y = 0; y < height; ++y)
			{
				for (int x = 0; x < width; ++x)
				{
					const int x0 = x * 2 < source.Width() ? x * 2 : source.Width() - 1;
					const int y0 = y * 2 < source.Height() ? y * 2 : source.Height() - 1;
					const int x1 = x0 + 1 < source.Width() ? x0 + 1 : x0;
					const int y1 = y0 + 1 < source.Height() ? y0 + 1 : y0;

					std::uint8_t red[4] = {};
					std::uint8_t green[4] = {};
					std::uint8_t blue[4] = {};
					std::uint8_t alpha[4] = {};
					source.LoadRgba8(x0, y0, red[0], green[0], blue[0], alpha[0]);
					source.LoadRgba8(x1, y0, red[1], green[1], blue[1], alpha[1]);
					source.LoadRgba8(x0, y1, red[2], green[2], blue[2], alpha[2]);
					source.LoadRgba8(x1, y1, red[3], green[3], blue[3], alpha[3]);

					int redSum = 0;
					int greenSum = 0;
					int blueSum = 0;
					int alphaSum = 0;
					for (int i = 0; i < 4; ++i)
					{
						redSum += red[i];
						greenSum += green[i];
						blueSum += blue[i];
						alphaSum += alpha[i];
					}

					destination.StoreRgba8(
						x, y, static_cast<std::uint8_t>(redSum / 4), static_cast<std::uint8_t>(greenSum / 4),
						static_cast<std::uint8_t>(blueSum / 4), static_cast<std::uint8_t>(alphaSum / 4));
				}
			}

			return destination;
		}

		Image DownsampleRgb32(const Image& source)
		{
			const int width = NextMipSize(source.Width());
			const int height = NextMipSize(source.Height());
			Image destination = Image::AllocateRgb32(width, height);

			for (int y = 0; y < height; ++y)
			{
				for (int x = 0; x < width; ++x)
				{
					const int x0 = x * 2 < source.Width() ? x * 2 : source.Width() - 1;
					const int y0 = y * 2 < source.Height() ? y * 2 : source.Height() - 1;
					const int x1 = x0 + 1 < source.Width() ? x0 + 1 : x0;
					const int y1 = y0 + 1 < source.Height() ? y0 + 1 : y0;
					const Vector3 average = (source.LoadRgb32(x0, y0) + source.LoadRgb32(x1, y0) +
											 source.LoadRgb32(x0, y1) + source.LoadRgb32(x1, y1)) *
											0.25f;
					destination.StoreRgb32(x, y, average);
				}
			}

			return destination;
		}

	} // namespace

	float WrapTextureCoordinate(float unit, TextureWrap wrap)
	{
		switch (wrap)
		{
			case TextureWrap::ClampToEdge:
				return std::clamp(unit, 0.0f, 1.0f);
			case TextureWrap::Repeat:
			{
				const float wrapped = unit - std::floor(unit);
				return wrapped < 0.0f ? wrapped + 1.0f : wrapped;
			}
			case TextureWrap::MirroredRepeat:
			{
				const float doubled = unit < 0.0f ? -unit : unit;
				const float pair = std::floor(doubled);
				const float fraction = doubled - pair;
				const int tile = static_cast<int>(pair);
				return (tile & 1) == 0 ? fraction : 1.0f - fraction;
			}
		}

		return std::clamp(unit, 0.0f, 1.0f);
	}

	Texture Texture::FromImage(Image image, TextureSampler sampler, std::string name)
	{
		Texture texture;
		texture.Name = std::move(name);
		texture.Sampler = sampler;
		if (image.IsEmpty())
			return texture;

		texture.Mips.push_back(std::move(image));
		while (texture.Mips.back().Width() > 1 || texture.Mips.back().Height() > 1)
		{
			const Image& source = texture.Mips.back();
			if (source.IsFloat())
				texture.Mips.push_back(DownsampleRgb32(source));
			else
				texture.Mips.push_back(DownsampleRgba8(source));
		}

		return texture;
	}

} // namespace Tension
