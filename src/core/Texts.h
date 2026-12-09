#pragma once
// SPDX-License-Identifier: MIT
//
// Every text the mod writes for people: the player-facing texts for what ULANA cannot report itself (ULANA
// owns the outcome of every request it answers, through its notifications), the texts for protocol result
// codes, and the roleplay sentences the characters receive (reasons, event texts). Roleplay texts are full
// sentences ending with a period, never technical.

#include <string>
#include <string_view>

namespace core::texts
{
	// The game's word for the player's companions.
	struct Terms
	{
		std::string companion = "companion";
		std::string companions = "companions";
	};

	// ---- local, player-facing (no request was sent, so ULANA has nothing to report) ----
	std::string NotRunning();                           // a command while ULANA is not connected
	std::string NobodyTargeted();                       // Add with no target
	std::string CannotTalk(std::string_view a_name);    // Add on a character that cannot take part ("" = unnamed)
	std::string NoCompanionNearby(const Terms& a_terms);
	std::string CompanionsAlreadyIn(const Terms& a_terms);
	std::string ExclusiveFullscreen();                  // the overlay cannot show

	// ---- protocol result codes -> player-facing text ("" for done) ----
	std::string ResultText(std::string_view a_code, std::string_view a_who);

	// ---- roleplay (reasons, game_event texts, action_result reasons) ----
	std::string Killed(std::string_view a_name, std::string_view a_killer);       // "<Name> was killed by <Killer>."
	std::string Died(std::string_view a_name);                                    // "<Name> died."
	std::string OutOfEarshot(std::string_view a_name);
	std::string HasLeft(std::string_view a_name);
	std::string CannotDoThatNow(std::string_view a_name);                         // an action that failed
}
