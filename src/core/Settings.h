#pragma once
// SPDX-License-Identifier: MIT
//
// The mod settings' current values, typed from the manifest. ULANA owns them: the declared defaults until the
// first welcome, then welcome.mod_settings and settings_changed.mod_settings, applied at once. Values are
// coerced to the declared type and clamped to min / max; a choice outside its options, a wrong type or an unknown
// id is ignored. The mod has no settings file of its own.

#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "core/Manifest.h"

namespace core
{
	class Settings
	{
	public:
		using Listener = std::function<void(const std::vector<std::string>& a_changed)>;

		Settings();

		// Back to the declared defaults (a new welcome describes the whole state). Returns the ids that changed.
		std::vector<std::string> Reset();
		// Applies a mod_settings object over the current values. Returns the ids that changed.
		std::vector<std::string> Apply(const json& a_modSettings);
		// The declared defaults overlaid with a_modSettings (ULANA's whole state for this mod), in one step.
		// Returns the ids that changed.
		std::vector<std::string> Assign(const json& a_modSettings);
		// Called after Reset / Apply with the ids that changed (not called when nothing changed).
		void OnChanged(Listener a_listener);

		bool Bool(std::string_view a_id) const;
		int Int(std::string_view a_id) const;
		double Float(std::string_view a_id) const;
		const std::string& Text(std::string_view a_id) const;  // text, key and choice settings

		json ToJson() const;

	private:
		bool Set(const manifest::Setting& a_def, const json& a_value);
		void Notify(const std::vector<std::string>& a_changed);
		const json& Value(std::string_view a_id) const;

		std::map<std::string, json, std::less<>> _values;
		std::vector<Listener> _listeners;
	};

	// The vanilla dialogue blacklist: entries separated by ';', trimmed and lowercased, empty ones dropped.
	std::vector<std::string> BlacklistEntries(std::string_view a_text);
	// True when a_line contains one of the entries (case ignored).
	bool Blacklisted(std::string_view a_line, const std::vector<std::string>& a_entries);
}
