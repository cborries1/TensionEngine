#pragma once

#include "Tension/Renderer/Texture.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>

namespace Tension
{

	struct TextureAsset
	{
		Texture Pixels;
		std::uint64_t Revision = 0;
	};

	// Caches PNG and JPEG files decoded to RGBA8 with a full mip chain.
	// Pointers stay valid until the library is destroyed. A changed file is decoded again into the
	// same object with a new Revision.
	class TextureLibrary
	{
	public:
		const TextureAsset* Load(const std::filesystem::path& path, std::string& error);

	private:
		struct CachedTexture
		{
			std::filesystem::file_time_type Time{};
			std::uintmax_t Size = 0;
			std::unique_ptr<TextureAsset> Asset;
		};

		std::unordered_map<std::string, CachedTexture> m_Textures;
	};

} // namespace Tension
