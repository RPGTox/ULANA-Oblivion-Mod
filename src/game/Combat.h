#pragma once
// SPDX-License-Identifier: MIT
//
// Who hits and who kills: the engine marks OnHit, OnHitWith and OnDeath on the actor concerned (the events
// scripts receive), naming the attacker, the weapon or the killer. The plugin listens at that spot and queues
// what it sees; the world watcher reads the queue on the main thread.

#include <cstdint>
#include <vector>

namespace game::Combat
{
	struct Mark
	{
		enum class Kind
		{
			kHit,      // other = the attacker (an actor), or 0
			kHitWith,  // other = the weapon (a form)
			kDeath,    // other = the killer (an actor), or 0
		};
		Kind kind;
		std::uint32_t actor = 0;  // the actor hit or killed (form id)
		std::uint32_t other = 0;
	};

	bool Install();               // false: the engine code is not the expected one (nothing is patched)
	std::vector<Mark> Drain();    // what was marked since the last call, in order
	void Clear();
}
