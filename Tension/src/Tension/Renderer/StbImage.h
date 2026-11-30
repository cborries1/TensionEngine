#pragma once

#include <cstdint>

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
	const char* StbFailureReason();

} // namespace Tension
