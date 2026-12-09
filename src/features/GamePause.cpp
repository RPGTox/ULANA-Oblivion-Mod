// SPDX-License-Identifier: MIT
#include "features/GamePause.h"

#include "core/Messages.h"

namespace features
{
	void GamePause::UpdateClock(core::GameClock::time_point a_now)
	{
		auto& clock = Ctx().clock;
		const auto pausedFor = clock.PausedFor(a_now);
		if (!clock.Update(Game().IsPaused(), a_now)) return;
		if (!clock.Paused()) {
			core::log::Debug("game resumed after {} ms", std::chrono::duration_cast<std::chrono::milliseconds>(pausedFor).count());
		}
		Link().Request("game_paused", core::msg::GamePaused(clock.Paused()));
	}

	void GamePause::OnConnected()
	{
		// ULANA starts every connection unpaused.
		if (Ctx().clock.Paused()) Link().Request("game_paused", core::msg::GamePaused(true));
	}
}
