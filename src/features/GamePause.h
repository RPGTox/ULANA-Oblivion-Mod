#pragma once
// SPDX-License-Identifier: MIT
//
// game_paused: the game's time stopped / resumed (a menu that pauses the game), sent at each change and again
// after every welcome while paused. Also keeps the game-aware clock: UpdateClock() runs first in every frame,
// before the link and the other features.

#include "features/Feature.h"

namespace features
{
	class GamePause final : public Feature
	{
	public:
		const char* Name() const override { return "GamePause"; }
		core::json Capability() const override { return { { "game_paused", true } }; }
		void OnConnected() override;

		void UpdateClock(core::GameClock::time_point a_now);
	};
}
