#pragma once

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace Tension
{

	// Interleaved float PCM. SampleRate is frames per second. Channels is the stride.
	struct AudioClip
	{
		std::uint32_t SampleRate = 0;
		std::uint32_t Channels = 0;
		std::vector<float> Samples;

		bool IsEmpty() const
		{
			return SampleRate == 0 || Channels == 0 || Samples.empty();
		}

		std::uint64_t FrameCount() const
		{
			return Channels == 0 ? 0 : Samples.size() / Channels;
		}
	};

	// Decodes sound files and mixes them. OpenPlayback is the only call that opens a device.
	// Mix writes the samples that playback would emit, and it does not open a device.
	class AudioDevice
	{
	public:
		struct LibraryVersion
		{
			int Major = 0;
			int Minor = 0;
			int Revision = 0;
		};

		AudioDevice();
		~AudioDevice();

		AudioDevice(const AudioDevice&) = delete;
		AudioDevice& operator=(const AudioDevice&) = delete;

		static LibraryVersion GetLibraryVersion();

		// Decodes a whole file into float PCM. The clip is limited to two minutes.
		static AudioClip Decode(const std::uint8_t* data, std::size_t size, std::string& error);

		// Starts a clip. The clip must stay alive until Stop or ClosePlayback.
		void Start(const AudioClip& clip, float volume, bool loop);
		void Stop();

		// Writes interleaved float frames at sampleRate. output is cleared first.
		void Mix(float* output, std::uint32_t frames, std::uint32_t channels, std::uint32_t sampleRate);

		bool OpenPlayback(std::string& error);
		void ClosePlayback();
		bool IsPlaybackOpen() const
		{
			return m_PlaybackOpen;
		}

	private:
		struct Playback;
		struct Voice
		{
			const AudioClip* Clip = nullptr;
			double Frame = 0.0;
			float Volume = 1.0f;
			bool Loop = false;
		};

		std::unique_ptr<Playback> m_Playback;
		std::vector<Voice> m_Voices;
		std::mutex m_Mutex;
		bool m_PlaybackOpen = false;
	};

} // namespace Tension
