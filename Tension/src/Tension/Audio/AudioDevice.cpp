#include "Tension/Audio/AudioDevice.h"

#include <miniaudio.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace Tension
{

	namespace
	{

		constexpr std::uint64_t MaxFrames = 120ull * 48000ull;

		float SampleChannel(const AudioClip& clip, double frame, std::uint32_t channel, bool loop)
		{
			const std::uint64_t count = clip.FrameCount();
			if (count == 0)
				return 0.0f;

			if (channel >= clip.Channels)
				channel = 0;

			double position = frame;
			if (loop)
			{
				position = std::fmod(position, static_cast<double>(count));
				if (position < 0.0)
					position += static_cast<double>(count);
			}
			else if (position < 0.0)
				position = 0.0;

			const auto index = static_cast<std::uint64_t>(position);
			if (index >= count)
				return 0.0f;

			const float first = clip.Samples[index * clip.Channels + channel];
			const float blend = static_cast<float>(position - static_cast<double>(index));
			const std::uint64_t next = index + 1;
			if (next >= count)
			{
				if (!loop || blend == 0.0f)
					return first;
				return first + (clip.Samples[channel] - first) * blend;
			}

			const float second = clip.Samples[next * clip.Channels + channel];
			return first + (second - first) * blend;
		}

		void DataCallback(ma_device* device, void* output, const void*, ma_uint32 frameCount)
		{
			auto* audio = static_cast<AudioDevice*>(device->pUserData);
			if (audio == nullptr || output == nullptr)
				return;

			audio->Mix(static_cast<float*>(output), frameCount, device->playback.channels, device->sampleRate);
		}

	} // namespace

	struct AudioDevice::Playback
	{
		ma_device Device{};
	};

	AudioDevice::AudioDevice() = default;

	AudioDevice::~AudioDevice()
	{
		ClosePlayback();
	}

	AudioDevice::LibraryVersion AudioDevice::GetLibraryVersion()
	{
		LibraryVersion version;
		version.Major = MA_VERSION_MAJOR;
		version.Minor = MA_VERSION_MINOR;
		version.Revision = MA_VERSION_REVISION;
		return version;
	}

	AudioClip AudioDevice::Decode(const std::uint8_t* data, std::size_t size, std::string& error)
	{
		error.clear();
		if (data == nullptr || size == 0)
		{
			error = "Sound file is empty";
			return {};
		}

		ma_decoder decoder;
		const ma_decoder_config config = ma_decoder_config_init(ma_format_f32, 0, 0);
		if (ma_decoder_init_memory(data, size, &config, &decoder) != MA_SUCCESS)
		{
			error = "Sound file could not be decoded";
			return {};
		}

		AudioClip clip;
		clip.SampleRate = decoder.outputSampleRate;
		clip.Channels = decoder.outputChannels;
		if (clip.SampleRate == 0 || clip.Channels == 0)
		{
			ma_decoder_uninit(&decoder);
			error = "Sound file could not be decoded";
			return {};
		}

		std::vector<float> chunk(static_cast<std::size_t>(4096 * clip.Channels));
		while (clip.FrameCount() < MaxFrames)
		{
			const std::uint64_t room = MaxFrames - clip.FrameCount();
			const ma_uint64 request = static_cast<ma_uint64>(std::min<std::uint64_t>(room, 4096));
			ma_uint64 read = 0;
			if (ma_decoder_read_pcm_frames(&decoder, chunk.data(), request, &read) != MA_SUCCESS && read == 0)
				break;
			if (read == 0)
				break;

			const std::size_t samples = static_cast<std::size_t>(read) * clip.Channels;
			clip.Samples.insert(clip.Samples.end(), chunk.begin(),
								chunk.begin() + static_cast<std::ptrdiff_t>(samples));
		}

		ma_decoder_uninit(&decoder);
		if (clip.IsEmpty())
		{
			error = "Sound file has no samples";
			return {};
		}

		return clip;
	}

	void AudioDevice::Start(const AudioClip& clip, float volume, bool loop)
	{
		if (clip.IsEmpty())
			return;

		Voice voice;
		voice.Clip = &clip;
		voice.Volume = std::max(volume, 0.0f);
		voice.Loop = loop;
		std::lock_guard<std::mutex> guard(m_Mutex);
		m_Voices.push_back(voice);
	}

	void AudioDevice::Stop()
	{
		std::lock_guard<std::mutex> guard(m_Mutex);
		m_Voices.clear();
	}

	void AudioDevice::Mix(float* output, std::uint32_t frames, std::uint32_t channels, std::uint32_t sampleRate)
	{
		if (output == nullptr || frames == 0 || channels == 0 || sampleRate == 0)
			return;

		std::fill(output, output + static_cast<std::size_t>(frames) * channels, 0.0f);
		std::lock_guard<std::mutex> guard(m_Mutex);
		for (Voice& voice : m_Voices)
		{
			if (voice.Clip == nullptr || voice.Clip->IsEmpty())
				continue;

			const double step = static_cast<double>(voice.Clip->SampleRate) / static_cast<double>(sampleRate);
			for (std::uint32_t frame = 0; frame < frames; ++frame)
			{
				if (!voice.Loop && voice.Frame >= static_cast<double>(voice.Clip->FrameCount()))
					break;

				const std::uint32_t sourceChannel = voice.Clip->Channels == 1 ? 0 : 0;
				const float mono = voice.Clip->Channels == 1
									   ? SampleChannel(*voice.Clip, voice.Frame, 0, voice.Loop) * voice.Volume
									   : 0.0f;
				for (std::uint32_t channel = 0; channel < channels; ++channel)
				{
					const float sample =
						voice.Clip->Channels == 1
							? mono
							: SampleChannel(*voice.Clip, voice.Frame,
											channel < voice.Clip->Channels ? channel : sourceChannel, voice.Loop) *
								  voice.Volume;
					output[static_cast<std::size_t>(frame) * channels + channel] += sample;
				}
				voice.Frame += step;
			}
		}

		m_Voices.erase(std::remove_if(m_Voices.begin(), m_Voices.end(),
									  [](const Voice& voice) {
										  return voice.Clip == nullptr ||
												 (!voice.Loop &&
												  voice.Frame >= static_cast<double>(voice.Clip->FrameCount()));
									  }),
					   m_Voices.end());
	}

	bool AudioDevice::OpenPlayback(std::string& error)
	{
		error.clear();
		if (m_PlaybackOpen)
			return true;

		m_Playback = std::make_unique<Playback>();
		ma_device_config config = ma_device_config_init(ma_device_type_playback);
		config.playback.format = ma_format_f32;
		config.playback.channels = 2;
		config.sampleRate = 48000;
		config.dataCallback = DataCallback;
		config.pUserData = this;
		if (ma_device_init(nullptr, &config, &m_Playback->Device) != MA_SUCCESS)
		{
			m_Playback.reset();
			error = "Sound playback device did not open";
			return false;
		}

		if (ma_device_start(&m_Playback->Device) != MA_SUCCESS)
		{
			ma_device_uninit(&m_Playback->Device);
			m_Playback.reset();
			error = "Sound playback device did not start";
			return false;
		}

		m_PlaybackOpen = true;
		return true;
	}

	void AudioDevice::ClosePlayback()
	{
		if (m_Playback != nullptr)
		{
			if (m_PlaybackOpen)
				ma_device_stop(&m_Playback->Device);
			ma_device_uninit(&m_Playback->Device);
			m_Playback.reset();
		}

		m_PlaybackOpen = false;
		Stop();
	}

} // namespace Tension
