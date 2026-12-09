#pragma once
// SPDX-License-Identifier: MIT
//
// The player's commands: Add to Conversation, Remove from Conversation, End Conversation, Add Followers to
// Conversation, from the keys (add_key, remove_key, end_key, add_companions_key), the lesser powers and spells
// (give_powers, give_spells) and the game's own dialogue lines. Every request carries no reason: ULANA reports
// the outcome to the player itself (its notifications), so the mod shows no text of its own for a result.
// Remove only removes a participant target; it never ends the conversation (End does).

#include <map>

#include "features/Characters.h"

namespace features
{
	class Commands final : public Feature
	{
	public:
		explicit Commands(Characters& a_characters) : _characters(a_characters) {}

		const char* Name() const override { return "Commands"; }
		void Install(Context& a_ctx) override;
		void OnSessionStart() override { RefreshEntryPoints(); }
		void Tick(core::GameClock::time_point a_now) override;

		// a_actor: the actor a dialogue line names (kNoActor: the player's current target).
		void Run(game::Command a_command, game::ActorId a_actor = game::kNoActor);
		// Gives or takes the spells / lesser powers as the settings say (retried until the player is ready).
		void RefreshEntryPoints();
		// Add Followers to Conversation: every follower within add_companions_radius_m who is not in yet. No reason.
		// a_quiet: no message when nobody is added. Returns true when a request was sent.
		bool AddFollowers(bool a_quiet);

	private:
		void Add(const std::vector<game::ActorId>& a_actors);
		void RefreshKeys();
		void OnKey(const core::KeyChord& a_chord);
		void NotifyOnce(const std::string& a_text);

		Characters& _characters;
		std::vector<std::pair<core::KeyChord, game::Command>> _bindings;
		bool _entryPointsPending = false;
		std::map<std::string, core::GameClock::time_point> _notified;
	};
}
