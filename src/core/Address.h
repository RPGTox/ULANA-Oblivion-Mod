#pragma once
// SPDX-License-Identifier: MIT
//
// The "who" rule: the mod addresses a character by its unique id when it has one, else by its name. ULANA may
// address a character by either, so an incoming reference matches the unique id or the name.

#include <string>
#include <string_view>

#include "core/Facts.h"

namespace core
{
	// The address the mod sends for this character.
	inline const std::string& Who(const Facts& a_f) { return a_f.unique_id.empty() ? a_f.name : a_f.unique_id; }

	// True when an incoming reference names this character.
	inline bool Refers(const Facts& a_f, std::string_view a_who)
	{
		return !a_who.empty() && ((!a_f.unique_id.empty() && a_f.unique_id == a_who) || a_f.name == a_who);
	}
}
