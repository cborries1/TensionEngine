#pragma once

#include <cstdint>
#include <vector>

namespace Tension
{

	struct StbDecoded
	{
		int Width = 0;
		int Height = 0;
		bool IsFloat = false;
		unsigned char* Bytes = nullptr;
		float* Floats = nullptr;
	};

	// Decodes PNG, JPEG, or Radiance RGBE (.hdr) from memory.
	// The pointer that is set must be released with StbFree.
	StbDecoded StbDecodeImage(const std::uint8_t* data, int size);
	void StbFree(void* memory);

	// Encodes tightly packed RGBA8 rows as PNG. Returns false when encoding fails.
	bool StbEncodePng(const std::uint8_t* rgba, int width, int height, std::vector<std::uint8_t>& output);
	const char* StbFailureReason();

} // namespace Tension
