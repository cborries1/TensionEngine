#include "Tension/Renderer/Readback.h"

#include "Tension/Renderer/StbImage.h"

#include <cstring>
#include <fstream>
#include <utility>
#include <vector>

namespace Tension
{

	bool ReadTextureRgba8(nvrhi::IDevice* device, nvrhi::ITexture* texture, Image& image, std::string& error)
	{
		if (device == nullptr || texture == nullptr)
		{
			error = "No texture to read";
			return false;
		}

		const nvrhi::TextureDesc& source = texture->getDesc();
		const bool bgra = source.format == nvrhi::Format::BGRA8_UNORM || source.format == nvrhi::Format::SBGRA8_UNORM;
		if (!bgra && source.format != nvrhi::Format::RGBA8_UNORM && source.format != nvrhi::Format::SRGBA8_UNORM)
		{
			error = "Only 8-bit RGBA textures can be read back";
			return false;
		}

		nvrhi::TextureDesc desc;
		desc.setWidth(source.width).setHeight(source.height).setFormat(source.format).setDebugName("Readback");
		nvrhi::StagingTextureHandle staging = device->createStagingTexture(desc, nvrhi::CpuAccessMode::Read);
		nvrhi::CommandListHandle commands = device->createCommandList();
		commands->open();
		commands->copyTexture(staging, nvrhi::TextureSlice(), texture, nvrhi::TextureSlice());
		commands->close();
		device->executeCommandList(commands);
		device->waitForIdle();

		std::size_t rowPitch = 0;
		const auto* mapped = static_cast<const std::uint8_t*>(
			device->mapStagingTexture(staging, nvrhi::TextureSlice(), nvrhi::CpuAccessMode::Read, &rowPitch));
		if (mapped == nullptr)
		{
			error = "Texture readback could not be mapped";
			return false;
		}

		Image result = Image::AllocateRgba8(static_cast<int>(source.width), static_cast<int>(source.height));
		std::uint8_t* pixels = result.Rgba8();
		const std::size_t rowBytes = static_cast<std::size_t>(source.width) * 4;
		for (std::uint32_t y = 0; y < source.height; ++y)
		{
			std::uint8_t* row = pixels + y * rowBytes;
			std::memcpy(row, mapped + y * rowPitch, rowBytes);
			if (bgra)
			{
				for (std::size_t x = 0; x < rowBytes; x += 4)
					std::swap(row[x], row[x + 2]);
			}
		}
		device->unmapStagingTexture(staging);
		image = std::move(result);
		return true;
	}

	bool WritePng(const Image& image, const std::filesystem::path& path, std::string& error)
	{
		if (image.IsEmpty() || image.IsFloat())
		{
			error = "Only RGBA8 images can be written as PNG";
			return false;
		}

		std::vector<std::uint8_t> encoded;
		if (!StbEncodePng(image.Rgba8(), image.Width(), image.Height(), encoded))
		{
			error = "PNG encoding failed";
			return false;
		}

		std::error_code directoryError;
		if (path.has_parent_path())
			std::filesystem::create_directories(path.parent_path(), directoryError);

		std::ofstream file(path, std::ios::binary);
		if (!file)
		{
			error = "Could not write " + path.generic_string();
			return false;
		}
		file.write(reinterpret_cast<const char*>(encoded.data()), static_cast<std::streamsize>(encoded.size()));
		if (!file)
		{
			error = "Could not write " + path.generic_string();
			return false;
		}
		return true;
	}

} // namespace Tension
