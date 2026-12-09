// SPDX-License-Identifier: MIT
#include "features/RosterSync.h"

namespace features
{
	using core::json;

	void RosterSync::Install(Context& a_ctx)
	{
		Feature::Install(a_ctx);
		Link().On("conversation_started", [this](const json& d, const link::Envelope&) {
			Roster().Started(d.value("participants", json::array()));
		});
		Link().On("conversation_ended", [this](const json&, const link::Envelope&) { Roster().Ended(); });
		Link().On("character_added", [this](const json& d, const link::Envelope&) {
			if (auto it = d.find("who"); it != d.end() && it->is_string()) Roster().Added(it->get<std::string>());
		});
		Link().On("character_removed", [this](const json& d, const link::Envelope&) {
			if (auto it = d.find("who"); it != d.end() && it->is_string()) Roster().Removed(it->get<std::string>());
		});
	}
}
