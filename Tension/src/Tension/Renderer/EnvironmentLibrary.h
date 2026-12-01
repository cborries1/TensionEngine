#pragma once

#include "Tension/Renderer/Image.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>

namespace Tension
{

	struct EnvironmentImage
	{
		Image Pixels;
		std::uint64_t Revision = 0;
	};

	// Caches decoded Radiance HDR (.hdr) environment images. The renderer bakes image-based
	// lighting from them on the GPU. Pointers stay valid until the library is destroyed.
	// A changed file is decoded again into the same object with a new Revision.
	class EnvironmentLibrary
	{
	public:
		const EnvironmentImage* Load(const std::filesystem::path& path, std::string& error);

	private:
		struct CachedImage
		{
			std::filesystem::file_time_type Time{};
			std::uintmax_t Size = 0;
			std::unique_ptr<EnvironmentImage> Image;
		};

		std::unordered_map<std::string, CachedImage> m_Images;
	};

} // namespace Tension
