#pragma once
// SPDX-License-Identifier: MIT
//
// The speakers' mouths. Oblivion moves a face only when its animation data reports a change from its Update, so the
// mod wraps that Update (BSFaceGenAnimationData, vtable slot of Oblivion.exe 1.2.0.416): after the engine's own
// work, a face the mod drives gets the mod's 16 speech phoneme weights and is reported changed, so the engine
// applies them in the same pass. The weights come from ULANA's phoneme timings (core::lip), else from the voice's
// loudness envelope, on the game clock.

#include <cstdint>
#include <memory>
#include <vector>

#include "core/Clock.h"
#include "core/LipTrack.h"

class Actor;

namespace game::Face
{
	bool Install();

	void Phonemes(std::uint32_t a_actor, std::shared_ptr<const core::lip::Track> a_track, core::GameClock::time_point a_start);
	void Envelope(std::uint32_t a_actor, std::vector<float> a_values, double a_rateHz, core::GameClock::time_point a_start);
	void Stop(std::uint32_t a_actor);
	void StopAll();
	// Per frame, main thread: the weights of every driven face at a_now (game clock).
	void Tick(core::GameClock::time_point a_now);
}
