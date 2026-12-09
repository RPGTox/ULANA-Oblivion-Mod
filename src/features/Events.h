#pragma once
// SPDX-License-Identifier: MIT
//
// game_event narration while a conversation runs, always with its kind (ULANA decides from the kind whether
// the participants react; the mod never sends npc_reaction for a declared kind). A kind is sent only while
// welcome / settings_changed tracked_events turns it on. Narration only: the removals are Membership's.

#include <map>

#include "features/Feature.h"

namespace features
{
	class Events final : public Feature
	{
	public:
		const char* Name() const override { return "Events"; }
		core::json Capability() const override;
		void Install(Context& a_ctx) override;

	private:
		void OnWorld(const game::WorldEvent& a_e);
		void Send(const std::string& a_text, const char* a_kind);
		bool Involved(game::ActorId a_actor);
		bool Participant(game::ActorId a_actor);
		bool Throttled(const std::string& a_key, std::chrono::seconds a_every);

		std::map<std::string, core::GameClock::time_point> _throttle;
	};
}
