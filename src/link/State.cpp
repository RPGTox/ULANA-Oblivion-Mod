// SPDX-License-Identifier: MIT
#include "link/State.h"

namespace link
{
	using core::json;

	void State::Welcome(const json& a_data)
	{
		*this = State{};
		_welcomed = true;
		if (auto it = a_data.find("ulana_version"); it != a_data.end() && it->is_string()) {
			_ulanaVersion = it->get<std::string>();
		}
		Merge(a_data);
	}

	void State::Changed(const json& a_data) { Merge(a_data); }

	void State::Merge(const json& a_d)
	{
		if (!a_d.is_object()) return;
		if (auto it = a_d.find("tracked_events"); it != a_d.end() && it->is_object()) {
			for (const auto& [k, v] : it->items()) {
				if (v.is_boolean()) _tracked[k] = v.get<bool>();
			}
		}
		if (auto it = a_d.find("enabled_actions"); it != a_d.end() && it->is_array()) {
			_actions.clear();
			for (const auto& a : *it) {
				if (a.is_string()) _actions.insert(a.get<std::string>());
			}
		}
		if (auto it = a_d.find("external_events"); it != a_d.end() && it->is_boolean()) {
			_externalEvents = it->get<bool>();
		}
		if (auto it = a_d.find("game_subtitles"); it != a_d.end() && it->is_string()) {
			const auto v = it->get<std::string>();
			if (v == "game_only" || v == "overlay_only" || v == "both") _gameSubtitles = v;
		}
		if (auto it = a_d.find("character_context"); it != a_d.end() && it->is_object()) {
			// The whole object on every change.
			auto side = [&](const char* a_name, std::map<std::string, bool>& a_out) {
				a_out.clear();
				if (auto s = it->find(a_name); s != it->end() && s->is_object()) {
					for (const auto& [k, v] : s->items()) {
						if (v.is_boolean()) a_out[k] = v.get<bool>();
					}
				}
			};
			side("player", _contextPlayer);
			side("npcs", _contextNpcs);
		}
		if (auto it = a_d.find("mod_settings"); it != a_d.end() && it->is_object()) {
			for (const auto& [k, v] : it->items()) _modSettings[k] = v;
		}
	}

	bool State::ContextEnabled(const std::string& a_key, bool a_forPlayer) const
	{
		const auto& side = a_forPlayer ? _contextPlayer : _contextNpcs;
		auto it = side.find(a_key);
		return it == side.end() || it->second;
	}

	bool State::Tracked(const std::string& a_kind) const
	{
		auto it = _tracked.find(a_kind);
		return it != _tracked.end() && it->second;
	}
}
