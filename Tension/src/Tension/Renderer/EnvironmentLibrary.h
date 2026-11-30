#pragma once

#include "Tension/Renderer/ImageBasedLight.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>

namespace Tension
{

	// Caches image-based light baked from Radiance HDR files.
	// Pointers stay valid until the library is destroyed. A changed file is baked again.
	class EnvironmentLibrary
	{
	public:
		const ImageBasedLight* Load(const std::filesystem::path& path, std::string& error);

		// Face sizes and sample counts used for a viewport bake.
		static IblSettings BakeSettings();

	private:
		struct CachedLight
		{
			std::filesystem::file_time_type Time{};
			std::uintmax_t Size = 0;
			std::unique_ptr<ImageBasedLight> Light;
		};

		std::unordered_map<std::string, CachedLight> m_Lights;
	};

} // namespace Tension
