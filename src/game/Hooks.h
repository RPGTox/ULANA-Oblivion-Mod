#pragma once
// SPDX-License-Identifier: MIT
//
// The plugin's two patches in Oblivion.exe 1.2.0.416, both made after every xOBSE plugin has loaded:
//  - the frame: a jmp in the engine's main loop, just before xOBSE's own hook, so the mod runs once per frame on
//    the main thread;
//  - ULANA's pause: the engine's "menu mode" test answers true while the pause is on, so the world stops as it
//    does under a menu, with no menu shown. The mod's own checks call the original test.

#include <functional>

namespace game::Hooks
{
	// Installs both patches. False when the frame hook could not be placed (nothing then runs).
	bool Install();
	void OnFrame(std::function<void()> a_fn);

	// The pause patch is in place (ULANA's pause can be offered).
	bool CanFreeze();
	void SetFrozen(bool a_on);
	bool Frozen();
	// The engine's own menu mode, ignoring ULANA's pause.
	bool MenuMode();
}
