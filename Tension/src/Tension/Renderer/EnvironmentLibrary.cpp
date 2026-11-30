#include "Tension/Renderer/EnvironmentLibrary.h"

#include "Tension/Renderer/ImageDecoder.h"

#include <cstdint>
#include <fstream>
#include <iterator>
#include <utility>
#include <vector>

namespace Tension
{

	IblSettings EnvironmentLibrary::BakeSettings()
	{
		IblSettings settings;
		settings.EnvironmentFaceSize = 32;
		settings.IrradianceFaceSize = 8;
		settings.SpecularFaceSize = 16;
		settings.SpecularMipCount = 4;
		settings.IrradianceSampleCount = 32;
		settings.SpecularSampleCount = 16;
		settings.BrdfLutSize = 16;
		settings.BrdfSampleCount = 16;
		return settings;
	}

	const ImageBasedLight* EnvironmentLibrary::Load(const std::filesystem::path& path, std::string& error)
	{
		error.clear();
		std::error_code fileError;
		if (!std::filesystem::is_regular_file(path, fileError))
		{
			error = "Environment file is missing";
			return nullptr;
		}

		const std::filesystem::path canonical = std::filesystem::weakly_canonical(path, fileError);
		const std::string key = (fileError ? path : canonical).generic_string();
		const auto time = std::filesystem::last_write_time(path, fileError);
		const auto size = std::filesystem::file_size(path, fileError);
		if (fileError)
		{
			error = "Environment file is missing";
			return nullptr;
		}

		const auto found = m_Lights.find(key);
		if (found != m_Lights.end() && found->second.Time == time && found->second.Size == size &&
			found->second.Light != nullptr)
			return found->second.Light.get();

		std::ifstream file(path, std::ios::binary);
		if (!file)
		{
			error = "Environment file could not be read";
			return nullptr;
		}

		const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
		const Image image = ImageDecoder::Decode(bytes.data(), bytes.size(), error);
		if (!error.empty())
			return nullptr;
		if (!image.IsFloat() || image.IsEmpty())
		{
			error = "Environment image must be a Radiance HDR";
			return nullptr;
		}

		std::string bakeError;
		ImageBasedLight light = ImageBasedLight::Bake(image, BakeSettings(), bakeError);
		if (!bakeError.empty() || !light.IsValid())
		{
			error = bakeError.empty() ? "Environment bake failed" : bakeError;
			return nullptr;
		}

		CachedLight cached;
		cached.Time = time;
		cached.Size = size;
		cached.Light = std::make_unique<ImageBasedLight>(std::move(light));
		const ImageBasedLight* stored = cached.Light.get();
		m_Lights.insert_or_assign(key, std::move(cached));
		return stored;
	}

} // namespace Tension
