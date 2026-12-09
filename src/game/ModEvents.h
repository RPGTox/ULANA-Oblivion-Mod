#pragma once
// SPDX-License-Identifier: MIT
//
// Events from other mods, two ways in:
//
// - Script mods: the quest ULANAEvents in ULANA.esp (variables Text, Source, Reaction, Send, Listening). A script
//   sets Text (and Source, Reaction), then Send to 1; the plugin reads them on the next frame and sets Send back
//   to 0. Listening is 1 while ULANA is connected and a conversation runs.
// - xOBSE plugins: a message to "ULANA" through xOBSE's messaging interface; the type picks the event, the data
//   is the UTF-8 text, the sending plugin is the source.
//
// Both are documented in the README. The events are read on the main thread.

#include <vector>

#include "game/GameAdapter.h"

struct OBSEStringVarInterface;
struct OBSEMessagingInterface;

namespace game::ModEvents
{
	// The API's event names, by reaction (0, 1, 2) and by plugin message type (1, 2, 3).
	const char* EventName(int a_reaction);  // nullptr when out of range

	void SetStringInterface(OBSEStringVarInterface* a_strings);
	// Every plugin is loaded: listen to their messages (xOBSE's own messages are not among them).
	void ListenToPlugins(OBSEMessagingInterface* a_messaging, std::uint32_t a_handle);

	// What other mods sent since the last call, in order (main thread).
	std::vector<ModEvent> Drain();
	// Shown to scripts as ULANAEvents.Listening.
	void SetListening(bool a_on);
	void Clear();  // a new session: anything pending is dropped
}
