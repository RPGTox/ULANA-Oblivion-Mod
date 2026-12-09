#pragma once
// SPDX-License-Identifier: MIT
//
// characters_update: who is there (the player first, then the followers and the participants), at session
// start, after each welcome, and when it changes (checked every 2 seconds, distances aside). Each character's
// facts carry its equipment as a character context block (key "equipment", declared in
// capabilities.context.characters), unless ULANA's character_context switched it off for its role. request_context
// is answered at once: the facts are sent again first when they changed, then a context_update with the world
// blocks (WorldContext) replies.

#include "features/Feature.h"
#include "features/WorldContext.h"

namespace features
{
	class Characters final : public Feature
	{
	public:
		explicit Characters(WorldContext& a_world) : _world(a_world) {}
		const char* Name() const override { return "Characters"; }
		core::json Capability() const override;
		void Install(Context& a_ctx) override;
		void OnSessionStart() override;
		void OnConnected() override;
		void Tick(core::GameClock::time_point a_now) override;

		// Sends characters_update now. False when the player is not ready (nothing sent).
		bool SendNow();
		// The game's facts of a character with the context blocks ULANA wants for its role.
		core::Facts FactsOf(game::ActorId a_actor);

	private:
		std::vector<core::Facts> Collect();

		WorldContext& _world;
		std::string _last;  // the last list sent, distances aside
		core::GameClock::time_point _next{};
	};
}
