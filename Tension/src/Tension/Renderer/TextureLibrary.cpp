#include "Tension/Renderer/TextureLibrary.h"

#include "Tension/Renderer/ImageDecoder.h"
#include "Tension/Renderer/Mesh.h"

#include <fstream>
#include <iterator>
#include <utility>
#include <vector>

namespace Tension
{

	const TextureAsset* TextureLibrary::Load(const std::filesystem::path& path, std::string& error)
	{
		error.clear();
		std::error_code fileError;
		if (!std::filesystem::is_regular_file(path, fileError))
		{
			error = "Texture file is missing: " + path.generic_string();
			return nullptr;
		}

		const std::filesystem::path canonical = std::filesystem::weakly_canonical(path, fileError);
		const std::string key = (fileError ? path : canonical).generic_string();
		const auto time = std::filesystem::last_write_time(path, fileError);
		const auto size = std::filesystem::file_size(path, fileError);
		if (fileError)
		{
			error = "Texture file is missing: " + path.generic_string();
			return nullptr;
		}

		auto found = m_Textures.find(key);
		if (found != m_Textures.end() && found->second.Time == time && found->second.Size == size)
			return found->second.Asset.get();

		std::ifstream file(path, std::ios::binary);
		if (!file)
		{
			error = "Texture file could not be read: " + path.generic_string();
			return nullptr;
		}

		const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
		Image image = ImageDecoder::Decode(bytes.data(), bytes.size(), error);
		if (!error.empty())
			return nullptr;
		if (image.IsFloat() || image.IsEmpty())
		{
			error = "Texture must be a PNG or JPEG image";
			return nullptr;
		}

		CachedTexture& cached = m_Textures[key];
		if (cached.Asset == nullptr)
			cached.Asset = std::make_unique<TextureAsset>();
		cached.Time = time;
		cached.Size = size;
		cached.Asset->Pixels = Texture::FromImage(std::move(image), TextureSampler{}, path.filename().string());
		cached.Asset->Revision = NextAssetRevision();
		return cached.Asset.get();
	}

} // namespace Tension
