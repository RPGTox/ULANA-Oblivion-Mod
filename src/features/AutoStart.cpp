// SPDX-License-Identifier: MIT
#include "features/AutoStart.h"

namespace features
{
	void AutoStart::OnSessionStart()
	{
		// A save was loaded (or a new game started): one automatic start may happen.
		_armed = true;
		_runningAt.reset();
	}

	void AutoStart::Drop(const char* a_why)
	{
		_armed = false;
		if (a_why) core::log::Info("auto start: {}", a_why);
	}

	void AutoStart::Tick(core::GameClock::time_point a_now)
	{
		if (!_armed) return;
		if (!_runningAt) {
			// The game runs: the player is in the world and no loading screen is up.
			if (Game().HostReady() && Game().InputBlocker() != "loading") _runningAt = a_now;
			return;
		}
		// The game clock stops while paused, so a menu right after the load does not count.
		if (a_now - *_runningAt < kSettle) return;
		if (!Link().Connected()) {
			if (a_now - *_runningAt > kWaitUlana) Drop("ULANA was not connected after the load");
			return;
		}
		if (!Settings().Bool(core::manifest::id::kAutoStartCompanions)) return Drop(nullptr);
		if (Roster().Running()) return Drop("a conversation already runs");
		if (!Game().InputBlocker().empty()) return;  // a menu, a dialogue, a cutscene: wait until the player can talk
		Drop(nullptr);
		if (_commands.AddFollowers(true)) core::log::Info("auto start: conversation with the followers");
	}
}
