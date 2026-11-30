#pragma once

#include "Tension/Audio/AudioDevice.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace Tension
{

	class Scene;

	struct PlaySound
	{
		const AudioClip* Clip = nullptr;
		float Volume = 1.0f;
		bool Loop = false;
	};

	// Caches decoded sound files. Pointers stay valid until the library is destroyed.
	// A changed file is decoded again.
	class SoundLibrary
	{
	public:
		const AudioClip* Load(const std::filesystem::path& path, std::string& error);

	private:
		struct CachedClip
		{
			std::filesystem::file_time_type Time{};
			std::uintmax_t Size = 0;
			std::unique_ptr<AudioClip> Clip;
		};

		std::unordered_map<std::string, CachedClip> m_Clips;
	};

	// Play-on-start sounds for entities that are not prefabs.
	// A missing file is skipped and reported in error. Other sounds are still returned.
	std::vector<PlaySound> CollectPlaySounds(const Scene& scene, SoundLibrary& library,
											 const std::filesystem::path& assetRoot, std::string& error);

} // namespace Tension
