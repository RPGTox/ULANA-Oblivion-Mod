#pragma once
// SPDX-License-Identifier: MIT
//
// The four lesser powers of ULANA.esp ("ULANA: Add to conversation", ...). Each casts a one-point, one-second
// Restore Fatigue on the player; the mod sees the power's effect appear on the player and runs the command. No
// script is involved.

#include <cstdint>
#include <functional>

#include "game/GameAdapter.h"

namespace game::Powers
{
	constexpr const char* kPluginName = "ULANA.esp";
	// The powers' form ids in ULANA.esp (without the load-order byte), in Command order 1..4.
	constexpr std::uint32_t kLocalIds[4] = { 0x000800, 0x000801, 0x000802, 0x000803 };

	// Gives or takes the powers. False when the player is not there yet.
	bool Give(bool a_on);
	// Per frame: a power just cast -> a_fn(its command).
	void Poll(const std::function<void(Command)>& a_fn);
	void Reset();
}
