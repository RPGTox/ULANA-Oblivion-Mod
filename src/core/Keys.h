#pragma once
// SPDX-License-Identifier: MIT
//
// Key names as ULANA's settings write them (W3C KeyboardEvent.code, with Shift+ / Ctrl+ / Alt+ / AltGr+) -> the game's
// key codes, through a game-specific table (Oblivion: DirectInput scan codes).

#include <cstdint>
#include <optional>
#include <string_view>

namespace core
{
	struct KeyChord
	{
		std::uint32_t code = 0;  // the game's key code; 0 = no key
		bool shift = false;
		bool ctrl = false;
		bool alt = false;
		bool altGr = false;  // the right Alt key: a modifier of its own (AltGr+KeyK is neither Alt+KeyK nor Ctrl+Alt+KeyK)
		bool Valid() const { return code != 0; }
		bool operator==(const KeyChord&) const = default;
	};

	// One KeyboardEvent.code name -> the game's key code (0 = unknown).
	std::uint32_t KeyCode(std::string_view a_code);
	// "KeyG", "Shift+KeyG", "Ctrl+Alt+F7", "AltGr+KeyK" -> the chord; nullopt for an unknown or empty name.
	std::optional<KeyChord> ParseKey(std::string_view a_name);
	// Whether a pressed chord fires a binding: the same main key and every modifier of the binding held. More
	// modifiers held do not prevent it (a modifier another program or mod holds down, a Shift held to run).
	// -1 = no match, else the binding's modifier count: of several matches, the most specific one fires.
	int MatchScore(const KeyChord& a_binding, const KeyChord& a_pressed);
}
