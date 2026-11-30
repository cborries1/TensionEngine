#include "Tension/Audio/SoundLibrary.h"

#include "Tension/Scene/Scene.h"

#include <fstream>
#include <iterator>

namespace Tension
{

	namespace
	{

		std::filesystem::path ResolveSound(const std::filesystem::path& path, const std::filesystem::path& assetRoot)
		{
			std::error_code error;
			if (path.is_absolute())
				return std::filesystem::exists(path, error) ? path : std::filesystem::path{};

			if (!assetRoot.empty())
			{
				const std::filesystem::path rooted = assetRoot / path;
				if (std::filesystem::exists(rooted, error))
					return rooted;
			}

			if (std::filesystem::exists(path, error))
				return path;
			return {};
		}

	} // namespace

	const AudioClip* SoundLibrary::Load(const std::filesystem::path& path, std::string& error)
	{
		error.clear();
		std::error_code fileError;
		if (!std::filesystem::is_regular_file(path, fileError))
		{
			error = "Sound file is missing";
			return nullptr;
		}

		const std::filesystem::path canonical = std::filesystem::weakly_canonical(path, fileError);
		const std::string key = (fileError ? path : canonical).generic_string();
		const auto time = std::filesystem::last_write_time(path, fileError);
		const auto size = std::filesystem::file_size(path, fileError);
		if (fileError)
		{
			error = "Sound file is missing";
			return nullptr;
		}

		const auto found = m_Clips.find(key);
		if (found != m_Clips.end() && found->second.Time == time && found->second.Size == size &&
			found->second.Clip != nullptr)
			return found->second.Clip.get();

		std::ifstream file(path, std::ios::binary);
		if (!file)
		{
			error = "Sound file could not be read";
			return nullptr;
		}

		const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
		AudioClip decoded = AudioDevice::Decode(bytes.data(), bytes.size(), error);
		if (decoded.IsEmpty())
		{
			if (error.empty())
				error = "Sound file could not be decoded";
			return nullptr;
		}

		CachedClip cached;
		cached.Time = time;
		cached.Size = size;
		cached.Clip = std::make_unique<AudioClip>(std::move(decoded));
		const AudioClip* stored = cached.Clip.get();
		m_Clips.insert_or_assign(key, std::move(cached));
		return stored;
	}

	std::vector<PlaySound> CollectPlaySounds(const Scene& scene, SoundLibrary& library,
											 const std::filesystem::path& assetRoot, std::string& error)
	{
		error.clear();
		std::vector<PlaySound> sounds;
		for (const Entity entity : scene.GetEntities())
		{
			if (scene.IsPrefab(entity))
				continue;

			const SoundComponent* component = scene.TryGetComponent<SoundComponent>(entity);
			if (component == nullptr || !component->PlayOnStart || component->AssetPath.empty())
				continue;

			const std::filesystem::path resolved = ResolveSound(component->AssetPath, assetRoot);
			if (resolved.empty())
			{
				if (error.empty())
					error = "Sound file is missing";
				continue;
			}

			std::string loadError;
			const AudioClip* clip = library.Load(resolved, loadError);
			if (clip == nullptr)
			{
				if (error.empty())
					error = loadError.empty() ? "Sound file could not be decoded" : loadError;
				continue;
			}

			PlaySound sound;
			sound.Clip = clip;
			sound.Volume = component->Volume;
			sound.Loop = component->Loop;
			sounds.push_back(sound);
		}

		return sounds;
	}

} // namespace Tension
