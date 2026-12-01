#pragma once

#include "Tension/Renderer/Image.h"

#include <nvrhi/nvrhi.h>

#include <filesystem>
#include <string>

namespace Tension
{

	// Copies mip 0 of an RGBA8 or BGRA8 texture into an RGBA8 image. Waits for the GPU.
	bool ReadTextureRgba8(nvrhi::IDevice* device, nvrhi::ITexture* texture, Image& image, std::string& error);

	// Writes an RGBA8 image as a PNG file.
	bool WritePng(const Image& image, const std::filesystem::path& path, std::string& error);

} // namespace Tension
