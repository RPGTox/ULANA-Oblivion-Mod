#pragma once
// SPDX-License-Identifier: MIT
//
// Game session ids: "<prefix><10 hex digits>", new on every load. Only [a-z0-9], so they are safe in file names
// and in message ids ("<session>_<6-digit seq>").

#include <cstdint>
#include <string>
#include <string_view>

namespace core
{
	// a_prefix: lowercase letters and digits (e.g. "sk"). a_random: the random bits (only 40 are used).
	std::string MakeSessionId(std::string_view a_prefix, std::uint64_t a_random);
	// A new id from the system's random source.
	std::string NewSessionId(std::string_view a_prefix);
	// True for "<a_prefix><10 lowercase hex digits>".
	bool ValidSessionId(std::string_view a_id, std::string_view a_prefix);
}
