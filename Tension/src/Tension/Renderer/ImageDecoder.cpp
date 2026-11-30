#include "Tension/Renderer/ImageDecoder.h"

#include "Tension/Renderer/StbImage.h"

namespace Tension
{

	Image ImageDecoder::Decode(const std::uint8_t* data, std::size_t size, std::string& error)
	{
		error.clear();
		if (data == nullptr || size == 0 || size > static_cast<std::size_t>(0x7fffffff))
		{
			error = "Image data is empty";
			return {};
		}

		const StbDecoded decoded = StbDecodeImage(data, static_cast<int>(size));
		if (decoded.Width <= 0 || decoded.Height <= 0 || (decoded.Bytes == nullptr && decoded.Floats == nullptr))
		{
			error = StbFailureReason();
			StbFree(decoded.Bytes);
			StbFree(decoded.Floats);
			return {};
		}

		if (decoded.IsFloat)
		{
			Image image = Image::AllocateRgb32(decoded.Width, decoded.Height);
			const std::size_t count =
				static_cast<std::size_t>(decoded.Width) * static_cast<std::size_t>(decoded.Height) * 3u;
			for (std::size_t i = 0; i < count; ++i)
				image.Rgb32()[i] = decoded.Floats[i];

			StbFree(decoded.Floats);
			return image;
		}

		Image image = Image::AllocateRgba8(decoded.Width, decoded.Height);
		const std::size_t count =
			static_cast<std::size_t>(decoded.Width) * static_cast<std::size_t>(decoded.Height) * 4u;
		for (std::size_t i = 0; i < count; ++i)
			image.Rgba8()[i] = decoded.Bytes[i];

		StbFree(decoded.Bytes);
		return image;
	}

} // namespace Tension
