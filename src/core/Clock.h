#pragma once
// SPDX-License-Identifier: MIT
//
// The game-aware clock: steady time that stops while the game is paused. Every mod-side timer of a line (its
// lips, its subtitle, its end) counts on it, so a pause mid-line changes nothing once the game resumes.

#include <chrono>

namespace core
{
	class GameClock
	{
	public:
		using clock = std::chrono::steady_clock;
		using time_point = clock::time_point;

		// The game's pause state at a_now (steady time). Returns true when it changed.
		bool Update(bool a_paused, time_point a_now = clock::now())
		{
			if (a_paused == _paused) {
				return false;
			}
			if (a_paused) {
				_pausedAt = a_now;
			} else {
				_pausedTotal += a_now - _pausedAt;
			}
			_paused = a_paused;
			return true;
		}

		bool Paused() const { return _paused; }

		// Steady time without the paused spans (frozen while paused).
		time_point Now(time_point a_steadyNow = clock::now()) const
		{
			return (_paused ? _pausedAt : a_steadyNow) - _pausedTotal;
		}

		// How long the current pause has lasted (zero when running).
		clock::duration PausedFor(time_point a_steadyNow = clock::now()) const
		{
			return _paused ? a_steadyNow - _pausedAt : clock::duration::zero();
		}

	private:
		bool _paused = false;
		time_point _pausedAt{};
		clock::duration _pausedTotal{};
	};
}
