#include "Tension/Renderer/StbImage.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_HDR
#include <stb_image.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include <stb_image_write.h>

#include <vector>

namespace Tension
{

	StbDecoded StbDecodeImage(const std::uint8_t* data, int size)
	{
		StbDecoded decoded;
		if (data == nullptr || size <= 0)
			return decoded;

		if (stbi_is_hdr_from_memory(data, size) != 0)
		{
			int channels = 0;
			decoded.Floats = stbi_loadf_from_memory(data, size, &decoded.Width, &decoded.Height, &channels, 3);
			decoded.IsFloat = decoded.Floats != nullptr;
			return decoded;
		}

		int channels = 0;
		decoded.Bytes = stbi_load_from_memory(data, size, &decoded.Width, &decoded.Height, &channels, 4);
		return decoded;
	}

	bool StbEncodePng(const std::uint8_t* rgba, int width, int height, std::vector<std::uint8_t>& output)
	{
		output.clear();
		if (rgba == nullptr || width <= 0 || height <= 0)
			return false;

		const auto append = [](void* context, void* data, int size)
		{
			auto* bytes = static_cast<std::vector<std::uint8_t>*>(context);
			const auto* begin = static_cast<const std::uint8_t*>(data);
			bytes->insert(bytes->end(), begin, begin + size);
		};
		return stbi_write_png_to_func(append, &output, width, height, 4, rgba, width * 4) != 0;
	}

	void StbFree(void* memory)
	{
		stbi_image_free(memory);
	}

	const char* StbFailureReason()
	{
		const char* reason = stbi_failure_reason();
		return reason != nullptr ? reason : "unknown image decode failure";
	}

} // namespace Tension
