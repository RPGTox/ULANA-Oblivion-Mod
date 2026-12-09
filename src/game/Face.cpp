// SPDX-License-Identifier: MIT
#include "game/Face.h"

#include <windows.h>

#include <algorithm>
#include <chrono>
#include <map>
#include <mutex>
#include <unordered_map>

#include "core/Log.h"
#include "game/Engine.h"
#include "obse_common/SafeWrite.h"

namespace game::Face
{
	namespace
	{
		// BSFaceGenAnimationData::Update(float dt) -> changed, vtable slot (Oblivion.exe 1.2.0.416).
		constexpr UInt32 kUpdateSlot = 0x00A64328;
		constexpr UInt32 kUpdateOriginal = 0x0054C090;
		// Actor::GetFaceGenAnimationData() (thiscall): null for actors in low processing or without a face.
		constexpr UInt32 kGetAnimDataAddr = 0x005E12B0;
		// In the animation data: the phoneme keyframes' value arrays (output, then input) and the "changed" flag.
		constexpr std::size_t kPhonemeOutValues = 0x10C, kPhonemeOutCount = 0x110;
		constexpr std::size_t kPhonemeInValues = 0xD4, kPhonemeInCount = 0xD8;
		constexpr std::size_t kChanged = 0x1D7;
		constexpr int kRestFrames = 4;  // after a line, the mouth is set to rest for a few updates before being let go

		using UpdateFn = bool(__thiscall*)(void*, float);
		using GetAnimDataFn = void*(__thiscall*)(Actor*);

		struct Drive
		{
			std::shared_ptr<const core::lip::Track> track;
			std::vector<float> envelope;
			double rateHz = 30.0;
			core::GameClock::time_point start{};
			int restFrames = -1;  // >= 0: the line is over, resting
		};

		UpdateFn g_original = nullptr;
		bool g_installed = false;
		std::map<std::uint32_t, Drive> g_drives;  // main thread

		// Shared with the engine's face pass (whatever thread runs it).
		std::mutex g_lock;
		std::unordered_map<void*, core::lip::Weights> g_targets;

		void Write(void* a_ad, std::size_t a_values, std::size_t a_count, const core::lip::Weights& a_w)
		{
			auto base = static_cast<unsigned char*>(a_ad);
			float* values = *reinterpret_cast<float**>(base + a_values);
			const UInt32 count = *reinterpret_cast<UInt32*>(base + a_count);
			if (!values) return;
			const UInt32 n = std::min<UInt32>(count, core::lip::kShapeCount);
			for (UInt32 i = 0; i < n; ++i) values[i] = a_w[i];
		}

		bool __fastcall UpdateHook(void* a_ad, void* /*edx*/, float a_dt)
		{
			bool changed = g_original(a_ad, a_dt);
			std::lock_guard lock(g_lock);
			if (auto it = g_targets.find(a_ad); it != g_targets.end()) {
				Write(a_ad, kPhonemeOutValues, kPhonemeOutCount, it->second);
				Write(a_ad, kPhonemeInValues, kPhonemeInCount, it->second);  // a later engine timeline starts from here
				*(static_cast<unsigned char*>(a_ad) + kChanged) = 1;
				changed = true;
			}
			return changed;
		}

		void* AnimData(std::uint32_t a_actor)
		{
			Actor* a = Engine::ActorById(a_actor);
			if (!a || !Engine::Loaded(a)) return nullptr;
			return reinterpret_cast<GetAnimDataFn>(kGetAnimDataAddr)(a);
		}

		// The face of a line a_ms after its first sample; false once it is over.
		bool WeightsOf(const Drive& a_d, double a_ms, core::lip::Weights& a_out)
		{
			a_out.fill(0.0f);
			if (a_d.track) return core::lip::WeightsAt(*a_d.track, a_ms, a_out);
			const double open = core::lip::EnvelopeAt(a_d.envelope, a_d.rateHz, a_ms / 1000.0);
			if (open < 0) return false;
			// Loudness alone opens the jaw: the open-vowel shape, kept moderate.
			a_out[core::lip::kAah] = static_cast<float>(std::clamp(open, 0.0, 1.0) * 0.7);
			return true;
		}
	}

	bool Install()
	{
		if (g_installed) return true;
		const UInt32 current = *reinterpret_cast<const UInt32*>(kUpdateSlot);
		if (current != kUpdateOriginal) {
			core::log::Warn("face update slot holds 0x{:08X}, not 0x{:08X}: lip sync is off", current, kUpdateOriginal);
			return false;
		}
		g_original = reinterpret_cast<UpdateFn>(current);
		SafeWrite32(kUpdateSlot, reinterpret_cast<UInt32>(&UpdateHook));
		g_installed = true;
		core::log::Info("face hook installed");
		return true;
	}

	void Phonemes(std::uint32_t a_actor, std::shared_ptr<const core::lip::Track> a_track, core::GameClock::time_point a_start)
	{
		if (!g_installed || !a_track) return;
		g_drives[a_actor] = Drive{ std::move(a_track), {}, 30.0, a_start, -1 };
	}

	void Envelope(std::uint32_t a_actor, std::vector<float> a_values, double a_rateHz, core::GameClock::time_point a_start)
	{
		if (!g_installed || a_values.empty() || a_rateHz <= 0) return;
		g_drives[a_actor] = Drive{ nullptr, std::move(a_values), a_rateHz, a_start, -1 };
	}

	void Stop(std::uint32_t a_actor)
	{
		if (auto it = g_drives.find(a_actor); it != g_drives.end() && it->second.restFrames < 0) it->second.restFrames = kRestFrames;
	}

	void StopAll()
	{
		g_drives.clear();
		std::lock_guard lock(g_lock);
		g_targets.clear();
	}

	void Tick(core::GameClock::time_point a_now)
	{
		if (!g_installed) return;
		std::unordered_map<void*, core::lip::Weights> targets;
		for (auto it = g_drives.begin(); it != g_drives.end();) {
			Drive& d = it->second;
			core::lip::Weights w{};
			if (d.restFrames < 0) {
				const double ms = std::chrono::duration<double, std::milli>(a_now - d.start).count();
				if (!WeightsOf(d, ms, w)) d.restFrames = kRestFrames;
			}
			if (d.restFrames >= 0) {
				w.fill(0.0f);
				if (d.restFrames-- == 0) {
					it = g_drives.erase(it);
					continue;
				}
			}
			if (void* ad = AnimData(it->first)) targets[ad] = w;
			++it;
		}
		std::lock_guard lock(g_lock);
		g_targets.swap(targets);
	}
}
