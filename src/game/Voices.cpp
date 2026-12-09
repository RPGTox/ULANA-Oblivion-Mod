// SPDX-License-Identifier: MIT
#include "game/Voices.h"

#include <windows.h>
#include <xaudio2.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <map>
#include <memory>
#include <vector>

#include "core/Log.h"
#include "core/Wav.h"

namespace game::Voices
{
	namespace
	{
		constexpr double kPi = 3.14159265358979323846;
		constexpr double kFullVolumeM = 2.0;  // closer than this: full volume
		constexpr float kFloorGain = 0.12f;   // far voices stay audible (earshot removes speakers out of reach)

		struct Voice
		{
			std::uint32_t actor = 0;
			IXAudio2SourceVoice* source = nullptr;
			std::unique_ptr<std::string> bytes;  // the clip, at a fixed address while XAudio2 reads it
			std::uint16_t channels = 1;
		};

		IXAudio2* g_engine = nullptr;
		IXAudio2MasteringVoice* g_master = nullptr;
		UINT32 g_outChannels = 2;
		bool g_failed = false;
		bool g_held = false;
		Id g_next = 1;
		std::map<Id, Voice> g_voices;

		bool Ready()
		{
			if (g_engine) return true;
			if (g_failed) return false;
			const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
			(void)co;  // already initialised by the game in another mode: XAudio2 works either way
			HRESULT hr = XAudio2Create(&g_engine, 0, XAUDIO2_DEFAULT_PROCESSOR);
			if (FAILED(hr)) {
				core::log::Error("voices: XAudio2Create failed (0x{:08X})", static_cast<unsigned>(hr));
				g_failed = true;
				g_engine = nullptr;
				return false;
			}
			hr = g_engine->CreateMasteringVoice(&g_master);
			if (FAILED(hr)) {
				core::log::Error("voices: no audio output (0x{:08X})", static_cast<unsigned>(hr));
				g_engine->Release();
				g_engine = nullptr;
				g_failed = true;
				return false;
			}
			XAUDIO2_VOICE_DETAILS d{};
			g_master->GetVoiceDetails(&d);
			g_outChannels = std::max<UINT32>(1, d.InputChannels);
			core::log::Info("voices: XAudio2 ready, {} output channels", g_outChannels);
			return true;
		}

		void Destroy(Voice& a_v)
		{
			if (a_v.source) {
				a_v.source->Stop(0);
				a_v.source->FlushSourceBuffers();
				a_v.source->DestroyVoice();
				a_v.source = nullptr;
			}
		}

		// Equal-power stereo pan from the speaker's direction, attenuated with distance. Speakers 0/1 are front
		// left / right on every Windows layout; the other outputs get nothing.
		void Place(Voice& a_v, double a_pan, float a_gain)
		{
			const double angle = (std::clamp(a_pan, -1.0, 1.0) + 1.0) * kPi / 4.0;
			const float left = static_cast<float>(std::cos(angle)) * a_gain;
			const float right = static_cast<float>(std::sin(angle)) * a_gain;
			std::vector<float> m(static_cast<std::size_t>(a_v.channels) * g_outChannels, 0.0f);
			const float share = a_v.channels > 1 ? 1.0f / a_v.channels : 1.0f;
			for (UINT32 src = 0; src < a_v.channels; ++src) {
				if (g_outChannels == 1) {
					m[src] = a_gain * share;
					continue;
				}
				m[0 * a_v.channels + src] = left * share;
				m[1 * a_v.channels + src] = right * share;
			}
			a_v.source->SetOutputMatrix(g_master, a_v.channels, g_outChannels, m.data());
		}
	}

	Id Play(std::uint32_t a_actor, const std::string& a_clipUtf8, std::string& a_why)
	{
		if (!Ready()) {
			a_why = "no audio output";
			return 0;
		}
		Voice v;
		v.actor = a_actor;
		v.bytes = std::make_unique<std::string>(core::ReadFileBytes(a_clipUtf8));
		if (v.bytes->empty()) {
			a_why = "the clip cannot be read";
			return 0;
		}
		const auto wav = core::ParsePcmWav(*v.bytes);
		if (!wav || wav->data.empty()) {
			a_why = "the clip is not a PCM .wav";
			return 0;
		}
		WAVEFORMATEX fmt{};
		fmt.wFormatTag = WAVE_FORMAT_PCM;
		fmt.nChannels = wav->channels;
		fmt.nSamplesPerSec = wav->sampleRate;
		fmt.wBitsPerSample = wav->bitsPerSample;
		fmt.nBlockAlign = wav->blockAlign;
		fmt.nAvgBytesPerSec = wav->sampleRate * wav->blockAlign;
		HRESULT hr = g_engine->CreateSourceVoice(&v.source, &fmt);
		if (FAILED(hr)) {
			a_why = std::format("XAudio2 refused the clip's format (0x{:08X})", static_cast<unsigned>(hr));
			return 0;
		}
		v.channels = wav->channels;
		XAUDIO2_BUFFER buf{};
		buf.AudioBytes = static_cast<UINT32>(wav->data.size());
		buf.pAudioData = reinterpret_cast<const BYTE*>(wav->data.data());
		buf.Flags = XAUDIO2_END_OF_STREAM;
		hr = v.source->SubmitSourceBuffer(&buf);
		if (FAILED(hr)) {
			a_why = std::format("XAudio2 refused the clip (0x{:08X})", static_cast<unsigned>(hr));
			Destroy(v);
			return 0;
		}
		Place(v, 0.0, 1.0f);
		if (!g_held) {
			v.source->Start(0);
		}
		const Id id = g_next++;
		g_voices.emplace(id, std::move(v));
		return id;
	}

	bool Playing(Id a_id)
	{
		auto it = g_voices.find(a_id);
		if (it == g_voices.end() || !it->second.source) return false;
		XAUDIO2_VOICE_STATE s{};
		it->second.source->GetState(&s, XAUDIO2_VOICE_NOSAMPLESPLAYED);
		return s.BuffersQueued > 0;  // a line held by a pause before it started is still playing
	}

	void Release(Id a_id)
	{
		auto it = g_voices.find(a_id);
		if (it == g_voices.end()) return;
		Destroy(it->second);
		g_voices.erase(it);
	}

	void Hold(bool a_on)
	{
		if (a_on == g_held) return;
		g_held = a_on;
		for (auto& [id, v] : g_voices) {
			if (!v.source) continue;
			if (a_on) {
				v.source->Stop(0);  // Stop keeps the position: Start resumes there
			} else {
				v.source->Start(0);
			}
		}
	}

	void Update(const core::Vec3& a_listener, double a_heading, const PositionOf& a_positionOf, float a_volume)
	{
		if (!g_engine) return;
		g_master->SetVolume(std::clamp(a_volume, 0.0f, 1.0f));
		for (auto& [id, v] : g_voices) {
			if (!v.source) continue;
			const auto pos = a_positionOf ? a_positionOf(v.actor) : std::nullopt;
			if (!pos) continue;  // keeps its last placement
			const core::Vec3 rel = core::ToFrame(*pos - a_listener, a_heading);
			const double flat = std::sqrt(rel.x * rel.x + rel.z * rel.z);
			const double dist = core::Length(rel);
			const double pan = flat > 0.25 ? rel.x / flat : 0.0;  // right above the listener: centred
			const float gain = dist <= kFullVolumeM ? 1.0f : std::max(kFloorGain, static_cast<float>(kFullVolumeM / dist));
			Place(v, pan, gain);
		}
	}

	void StopAll()
	{
		for (auto& [id, v] : g_voices) Destroy(v);
		g_voices.clear();
		g_held = false;
	}

	void Shutdown()
	{
		StopAll();
		if (g_master) {
			g_master->DestroyVoice();
			g_master = nullptr;
		}
		if (g_engine) {
			g_engine->Release();
			g_engine = nullptr;
		}
	}
}
