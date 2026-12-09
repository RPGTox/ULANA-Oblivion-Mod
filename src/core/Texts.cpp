// SPDX-License-Identifier: MIT
#include "core/Texts.h"

#include <format>

namespace core::texts
{
	namespace
	{
		std::string Or(std::string_view a_name, std::string_view a_fallback)
		{
			return std::string(a_name.empty() ? a_fallback : a_name);
		}
	}

	std::string NotRunning() { return "ULANA is not running."; }
	std::string NobodyTargeted() { return "Nobody to talk to."; }

	std::string CannotTalk(std::string_view a_name)
	{
		return a_name.empty() ? std::string("That character cannot talk.") : std::format("{} cannot talk.", a_name);
	}

	std::string NoCompanionNearby(const Terms& a_t) { return std::format("No {} nearby.", a_t.companion); }

	std::string CompanionsAlreadyIn(const Terms& a_t)
	{
		return std::format("Every {} nearby is already in the conversation.", a_t.companion);
	}

	std::string ExclusiveFullscreen()
	{
		return "ULANA: the game runs in exclusive fullscreen, so ULANA's overlay (subtitles, text box) cannot show "
		       "over it.\n\nChoose windowed or borderless windowed mode, then restart the game.";
	}

	std::string ResultText(std::string_view a_code, std::string_view a_who)
	{
		const std::string who = Or(a_who, "That character");
		if (a_code == "done") return {};
		if (a_code == "ignored:already_in") return who + " is already in the conversation.";
		if (a_code == "ignored:not_in") return who + " is not in the conversation.";
		if (a_code == "ignored:no_conversation") return "No conversation is running.";
		if (a_code == "ignored:speaker_not_in") return who + " is not in the conversation.";
		if (a_code == "ignored:old_session") return "That was for an earlier game session.";
		if (a_code == "ignored:unknown_type") return "ULANA does not know that request.";
		if (a_code == "ignored:external_off") return "Events from other mods are turned off in ULANA.";
		if (a_code == "refused:name_present") return "A character with that name is already in the conversation.";
		if (a_code == "refused:invalid_name") return who + "'s name cannot be used in a conversation.";
		if (a_code == "refused:one_player") return "The player character is missing or listed twice.";
		if (a_code == "refused:not_allowed") return "ULANA does not allow that now.";
		if (a_code == "refused:invalid") return "ULANA refused the request.";
		return "ULANA did not do that.";
	}

	std::string Killed(std::string_view a_name, std::string_view a_killer)
	{
		return a_killer.empty() ? Died(a_name) : std::format("{} was killed by {}.", Or(a_name, "Someone"), a_killer);
	}

	std::string Died(std::string_view a_name) { return std::format("{} died.", Or(a_name, "Someone")); }


	std::string OutOfEarshot(std::string_view a_name) { return std::format("{} is out of earshot.", Or(a_name, "Someone")); }
	std::string CannotDoThatNow(std::string_view a_name) { return std::format("{} cannot do that now.", Or(a_name, "They")); }

	std::string HasLeft(std::string_view a_name) { return std::format("{} has left.", Or(a_name, "Someone")); }
}
