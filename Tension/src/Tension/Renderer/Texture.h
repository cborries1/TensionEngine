#pragma once

#include "Tension/Renderer/Image.h"

#include <string>
#include <vector>

namespace Tension
{

	enum class TextureFilter
	{
		Nearest,
		Linear
	};

	enum class TextureWrap
	{
		Repeat,
		ClampToEdge,
		MirroredRepeat
	};

	struct TextureSampler
	{
		TextureFilter Minification = TextureFilter::Linear;
		TextureFilter Magnification = TextureFilter::Linear;
		bool MipLinear = true;
		TextureWrap WrapU = TextureWrap::Repeat;
		TextureWrap WrapV = TextureWrap::Repeat;
	};

	// A decoded texture and the mip chain generated from its base image.
	// Mips[0] is the base image. Each following mip is the box-filtered reduction.
	struct Texture
	{
		std::string Name;
		std::vector<Image> Mips;
		TextureSampler Sampler;

		static Texture FromImage(Image image, TextureSampler sampler, std::string name);

		bool IsEmpty() const
		{
			return Mips.empty() || Mips.front().IsEmpty();
		}

		const Image& Base() const
		{
			return Mips.front();
		}
	};

	float WrapTextureCoordinate(float unit, TextureWrap wrap);

} // namespace Tension
