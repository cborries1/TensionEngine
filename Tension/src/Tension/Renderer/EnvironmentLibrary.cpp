#include "Tension/Renderer/EnvironmentLibrary.h"

#include "Tension/Renderer/ImageDecoder.h"
#include "Tension/Renderer/Mesh.h"

#include <fstream>
#include <iterator>
#include <utility>
#include <vector>

namespace Tension
{

	const EnvironmentImage* EnvironmentLibrary::Load(const std::filesystem::path& path, std::string& error)
	{
		error.clear();
		std::error_code fileError;
		if (!std::filesystem::is_regular_file(path, fileError))
		{
			error = "Environment file is missing: " + path.generic_string();
			return nullptr;
		}

		const std::filesystem::path canonical = std::filesystem::weakly_canonical(path, fileError);
		const std::string key = (fileError ? path : canonical).generic_string();
		const auto time = std::filesystem::last_write_time(path, fileError);
		const auto size = std::filesystem::file_size(path, fileError);
		if (fileError)
		{
			error = "Environment file is missing: " + path.generic_string();
			return nullptr;
		}

		auto found = m_Images.find(key);
		if (found != m_Images.end() && found->second.Time == time && found->second.Size == size)
			return found->second.Image.get();

		std::ifstream file(path, std::ios::binary);
		if (!file)
		{
			error = "Environment file could not be read: " + path.generic_string();
			return nullptr;
		}

		const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
		Image image = ImageDecoder::Decode(bytes.data(), bytes.size(), error);
		if (!error.empty())
			return nullptr;
		if (!image.IsFloat() || image.IsEmpty())
		{
			error = "Environment image must be a Radiance HDR (.hdr) file";
			return nullptr;
		}

		CachedImage& cached = m_Images[key];
		if (cached.Image == nullptr)
			cached.Image = std::make_unique<EnvironmentImage>();
		cached.Time = time;
		cached.Size = size;
		cached.Image->Pixels = std::move(image);
		cached.Image->Revision = NextAssetRevision();
		return cached.Image.get();
	}

} // namespace Tension
