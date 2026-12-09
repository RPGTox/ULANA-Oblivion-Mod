#pragma once
// SPDX-License-Identifier: MIT
//
// The running conversation's participants, as ULANA reports them (conversation_started, character_added,
// character_removed, conversation_ended). Membership checks accept a unique id or a name.

#include <map>
#include <set>
#include <string>
#include <vector>

#include "core/Facts.h"

namespace core
{
	class Roster
	{
	public:
		void Started(const json& a_participants);
		void Ended();
		void Added(const std::string& a_who);
		void Removed(const std::string& a_who);

		bool Running() const { return _running; }
		bool Contains(const std::string& a_who) const { return _who.contains(a_who); }
		// True when the character (by unique id or by name) is a participant.
		bool Contains(const Facts& a_facts) const;
		// The participant addresses that name this character (its name first: names are unique in a
		// conversation, and ULANA accepts both).
		std::vector<std::string> AddressesOf(const Facts& a_facts) const;
		const std::set<std::string>& All() const { return _who; }

		// The name the player sees for an address, remembered when the mod added or met the character, so a
		// reason can name a participant who is no longer loaded. a_who when unknown.
		void RememberName(const std::string& a_who, const std::string& a_name);
		std::string NameOf(const std::string& a_who) const;

	private:
		bool _running = false;
		std::set<std::string> _who;
		std::map<std::string, std::string> _names;
	};
}
