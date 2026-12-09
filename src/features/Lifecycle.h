#pragma once
// SPDX-License-Identifier: MIT
//
// The game's lifecycle on the link: save marks (game_saved), the main menu and the game closing (goodbye_ULANA
// through Link::Stop: it ends the conversation at once). The new game_session after a load is sent by the entry
// layer (Link::NewSession) before every feature's OnSessionStart. Logs welcome / refused.

#include "features/Feature.h"

namespace features
{
	class Lifecycle final : public Feature
	{
	public:
		const char* Name() const override { return "Lifecycle"; }
		core::json Capability() const override { return { { "reports_saves", true } }; }
		void Install(Context& a_ctx) override;
		void Tick(core::GameClock::time_point a_now) override;

		// The game was saved (a_saveId: the save's name).
		void Saved(const std::string& a_saveId);
		// The player quit to the main menu.
		void MainMenu();
	};
}
