#pragma once
// SPDX-License-Identifier: MIT
//
// The local form ids of ULANA.esp's records, as tools/make_esp.py writes them (Engine::UlanaFormId gives the full
// id in the current load order). The lesser powers' ids are in game/Powers.h.

#include <cstdint>

namespace game::forms
{
	constexpr std::uint32_t kEventsQuest = 0x000804;
	constexpr std::uint32_t kFollowPackage = 0x000806;
	constexpr std::uint32_t kAddDialoguesGlobal = 0x000807;
	constexpr std::uint32_t kParticipantFaction = 0x000808;
	constexpr std::uint32_t kTalkTopic = 0x00080A;   // "Let's talk. (Add to ULANA conversation)"
	constexpr std::uint32_t kLeaveTopic = 0x00080B;  // "That will be all. (Remove from ULANA conversation)"
}
