#pragma once
// SPDX-License-Identifier: MIT
//
// ULANA's state for this game, merged from welcome (the whole state) and settings_changed (the fields it
// carries). Features read it through these accessors only.

#include <map>
#include <set>
#include <string>

#include "core/Log.h"

namespace link
{
	class State
	{
	public:
		// A welcome: the state starts over from it.
		void Welcome(const core::json& a_data);
		// A settings_changed: only the fields it carries change.
		void Changed(const core::json& a_data);

		// True when ULANA reports this event kind (a kind missing from tracked_events is off).
		bool Tracked(const std::string& a_kind) const;
		bool ActionEnabled(const std::string& a_id) const { return _actions.contains(a_id); }
		bool ExternalEvents() const { return _externalEvents; }
		// game_only (default) / overlay_only / both.
		const std::string& GameSubtitles() const { return _gameSubtitles; }
		const core::json& ModSettings() const { return _modSettings; }
		// Whether ULANA wants the character context kind a_key for the player character or for NPCs
		// (character_context): on when none was received or the key is not in it, off when the user switched it off.
		// Same rule as the SDK's ulana_context_enabled.
		bool ContextEnabled(const std::string& a_key, bool a_forPlayer) const;
		const std::string& UlanaVersion() const { return _ulanaVersion; }
		bool Welcomed() const { return _welcomed; }

	private:
		void Merge(const core::json& a_data);

		bool _welcomed = false;
		std::string _ulanaVersion;
		std::map<std::string, bool> _tracked;
		std::set<std::string> _actions;
		bool _externalEvents = true;
		std::string _gameSubtitles = "game_only";
		core::json _modSettings = core::json::object();
		std::map<std::string, bool> _contextPlayer;
		std::map<std::string, bool> _contextNpcs;
	};
}
