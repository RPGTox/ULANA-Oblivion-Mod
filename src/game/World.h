#pragma once
// SPDX-License-Identifier: MIT
//
// What happens around the player, read from the game's state four times a second (xOBSE offers plugins no event
// callbacks): deaths, health lost in a fight, combat starting and ending, the place the player is in, and the
// loading screens that move the player. The player and the actors in high processing are watched. The attacker,
// the weapon and the killer come from the engine's own hit and death marks (game/Combat); a death marked by the
// engine is told at once, for any actor.

#include <functional>
#include <unordered_map>
#include <unordered_set>

#include "core/Clock.h"
#include "game/GameAdapter.h"

namespace game
{
	class World
	{
	public:
		using Sink = std::function<void(const WorldEvent&)>;

		void Reset();  // a new session: the current state is the baseline, nothing is reported for it
		void Tick(core::GameClock::time_point a_now, const Sink& a_sink);

	private:
		struct Seen
		{
			bool dead = false;
			float health = 0;
			bool combat = false;
			bool told = false;  // its combat start was reported
			core::GameClock::time_point calmSince{};
		};

		struct Blow
		{
			ActorId attacker = kNoActor;
			std::uint32_t weapon = 0;
			core::GameClock::time_point at{};
		};
		void ReadMarks(core::GameClock::time_point a_now, const Sink& a_sink);
		// The last blow an actor took, if recent enough to have caused what is seen now.
		const Blow* RecentBlow(ActorId a_actor, core::GameClock::time_point a_now) const;
		void Attribute(WorldEvent& a_e, core::GameClock::time_point a_now) const;

		std::unordered_map<ActorId, Seen> _seen;
		std::unordered_map<ActorId, Blow> _blows;
		std::unordered_set<ActorId> _deathTold;  // deaths already told from the engine's mark
		std::string _place;
		bool _primed = false;
		bool _loading = false;
		core::GameClock::time_point _next{};
	};
}
