#pragma once
// SPDX-License-Identifier: MIT
//
// The removals the game itself causes, always applied (never gated by tracked_events), each with a roleplay
// reason: a participant who dies, unloads (3 s grace for cell changes, 30 s for a follower) or goes out of
// earshot (earshot_m, 0 = never); nothing is judged while the game is paused or loading, nor 10 s after; one knocked unconscious (bleeding out) stays: it is only a game event. The conversation ends when
// the player dies. Fast travel keeps it: the followers arrive with the player (a grace while they are placed),
// those left behind leave as unloaded. Loads and the main menu need nothing here: game_session and
// goodbye_ULANA end the conversation.

#include <map>
#include <set>

#include "features/Feature.h"

namespace features
{
	class Membership final : public Feature
	{
	public:
		const char* Name() const override { return "Membership"; }
		void Install(Context& a_ctx) override;
		void OnSessionEnd() override { Clear(); }
		void OnDisconnected() override { Clear(); }
		void Tick(core::GameClock::time_point a_now) override;

	private:
		void OnWorld(const game::WorldEvent& a_e);
		void Remove(const std::string& a_who, const std::string& a_reason);
		void End(const std::string& a_reason);
		void Check();
		void Clear();

		std::map<std::string, int> _missing;  // participant -> seconds not found
		std::set<std::string> _removing;      // removal sent, waiting for its result
		std::set<std::string> _followers;     // participants seen loaded as the player's followers
		core::GameClock::time_point _next{};
		int _travelGrace = 0;  // checks (one a second) skipped after a fast travel
	};
}
