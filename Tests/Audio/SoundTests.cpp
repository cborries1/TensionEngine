#include <doctest/doctest.h>

#include "EditorSession.h"

#include "Tension/Audio/AudioDevice.h"
#include "Tension/Audio/SoundLibrary.h"
#include "Tension/Scene/SceneDocument.h"

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

namespace
{

	void Write32(std::vector<std::uint8_t>& bytes, std::uint32_t value)
	{
		bytes.push_back(static_cast<std::uint8_t>(value & 0xffu));
		bytes.push_back(static_cast<std::uint8_t>((value >> 8) & 0xffu));
		bytes.push_back(static_cast<std::uint8_t>((value >> 16) & 0xffu));
		bytes.push_back(static_cast<std::uint8_t>((value >> 24) & 0xffu));
	}

	void Write16(std::vector<std::uint8_t>& bytes, std::uint16_t value)
	{
		bytes.push_back(static_cast<std::uint8_t>(value & 0xffu));
		bytes.push_back(static_cast<std::uint8_t>((value >> 8) & 0xffu));
	}

	std::vector<std::uint8_t> MonoWav(std::uint32_t sampleRate, const std::int16_t* samples, std::uint32_t count)
	{
		std::vector<std::uint8_t> bytes;
		bytes.insert(bytes.end(), {'R', 'I', 'F', 'F'});
		Write32(bytes, 36 + count * 2);
		bytes.insert(bytes.end(), {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '});
		Write32(bytes, 16);
		Write16(bytes, 1);
		Write16(bytes, 1);
		Write32(bytes, sampleRate);
		Write32(bytes, sampleRate * 2);
		Write16(bytes, 2);
		Write16(bytes, 16);
		bytes.insert(bytes.end(), {'d', 'a', 't', 'a'});
		Write32(bytes, count * 2);
		for (std::uint32_t index = 0; index < count; ++index)
			Write16(bytes, static_cast<std::uint16_t>(samples[index]));
		return bytes;
	}

} // namespace

TEST_CASE("A wav decodes and mixes without opening a playback device")
{
	const std::int16_t samples[] = {16384, 0, -16384, 0};
	const std::vector<std::uint8_t> wav = MonoWav(1000, samples, 4);
	std::string error;
	const Tension::AudioClip clip = Tension::AudioDevice::Decode(wav.data(), wav.size(), error);
	CHECK(error.empty());
	CHECK(clip.SampleRate == 1000);
	CHECK(clip.Channels == 1);
	CHECK(clip.FrameCount() == 4);
	CHECK(clip.Samples[0] == doctest::Approx(0.5f).epsilon(0.02));
	CHECK(clip.Samples[2] == doctest::Approx(-0.5f).epsilon(0.02));

	Tension::AudioDevice device;
	CHECK_FALSE(device.IsPlaybackOpen());
	device.Start(clip, 1.0f, false);
	std::vector<float> mixed(8, 0.0f);
	device.Mix(mixed.data(), 4, 2, 1000);
	CHECK_FALSE(device.IsPlaybackOpen());
	CHECK(mixed[0] == doctest::Approx(0.5f).epsilon(0.02));
	CHECK(mixed[1] == doctest::Approx(0.5f).epsilon(0.02));
	CHECK(mixed[4] == doctest::Approx(-0.5f).epsilon(0.02));

	std::vector<float> tail(4, 1.0f);
	device.Mix(tail.data(), 2, 2, 1000);
	CHECK(tail[0] == doctest::Approx(0.0f));
	CHECK(tail[1] == doctest::Approx(0.0f));
}

TEST_CASE("A looping sound repeats and a scene plays its assigned clip")
{
	const std::int16_t pulse[] = {32767, 0};
	const std::vector<std::uint8_t> wav = MonoWav(8000, pulse, 2);
	Tension::AudioClip clip;
	std::string error;
	clip = Tension::AudioDevice::Decode(wav.data(), wav.size(), error);
	REQUIRE(error.empty());

	Tension::AudioDevice device;
	device.Start(clip, 0.5f, true);
	std::vector<float> mixed(8, 0.0f);
	device.Mix(mixed.data(), 4, 2, 8000);
	CHECK(mixed[0] == doctest::Approx(0.5f).epsilon(0.02));
	CHECK(mixed[2] == doctest::Approx(0.0f).epsilon(0.02));
	CHECK(mixed[4] == doctest::Approx(0.5f).epsilon(0.02));
	CHECK_FALSE(device.IsPlaybackOpen());

	const std::filesystem::path directory = std::filesystem::temp_directory_path() / "tension-sound";
	std::filesystem::remove_all(directory);
	std::filesystem::create_directories(directory);
	{
		std::ofstream file(directory / "beep.wav", std::ios::binary);
		file.write(reinterpret_cast<const char*>(wav.data()), static_cast<std::streamsize>(wav.size()));
	}

	Tension::Editor::EditorSession session;
	session.SetAssetRoot(directory);
	REQUIRE(session.CreateEntity("Speaker"));
	Tension::SoundComponent sound;
	sound.AssetPath = "beep.wav";
	sound.Volume = 0.5f;
	sound.Loop = true;
	CHECK(session.SetSound(sound));

	const std::vector<Tension::PlaySound> playing = session.CollectPlaySounds(error);
	CHECK(error.empty());
	REQUIRE(playing.size() == 1);
	REQUIRE(playing[0].Clip != nullptr);
	CHECK(playing[0].Volume == doctest::Approx(0.5f));
	CHECK(playing[0].Loop);
	CHECK(playing[0].Clip->FrameCount() == 2);

	const std::filesystem::path scenePath = directory / "speaker.tscene";
	CHECK(session.Save(scenePath));
	Tension::Editor::EditorSession loaded;
	CHECK(loaded.Load(scenePath));
	const Tension::SoundComponent* stored =
		loaded.GetScene().TryGetComponent<Tension::SoundComponent>(loaded.GetScene().FindEntity("Speaker"));
	REQUIRE(stored != nullptr);
	CHECK(stored->AssetPath == "beep.wav");
	CHECK(stored->Volume == doctest::Approx(0.5f));
	CHECK(stored->Loop);
	CHECK(stored->PlayOnStart);

	CHECK(session.Undo());
	CHECK_FALSE(session.GetScene().HasComponent<Tension::SoundComponent>(session.GetScene().FindEntity("Speaker")));
	Tension::SoundComponent missing;
	missing.AssetPath = "missing.wav";
	CHECK_FALSE(session.SetSound(missing));
}
