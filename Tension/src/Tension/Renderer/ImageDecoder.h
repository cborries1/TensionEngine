#pragma once

#include "Tension/Renderer/Image.h"

#include <cstddef>
#include <cstdint>
#include <string>

namespace Tension
{

	// Decodes the image formats the renderer imports.
	// PNG and JPEG become RGBA8. Radiance RGBE (.hdr), the file format Poly Haven
	// publishes for HDRIs, becomes linear RGB32.
	class ImageDecoder
	{
	public:
		static Image Decode(const std::uint8_t* data, std::size_t size, std::string& error);
	};

} // namespace Tension
