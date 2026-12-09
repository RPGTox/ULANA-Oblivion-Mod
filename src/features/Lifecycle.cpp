// SPDX-License-Identifier: MIT
#include "features/Lifecycle.h"

#include <chrono>

#include "core/Messages.h"

namespace features
{
	using core::json;

	void Lifecycle::Install(Context& a_ctx)
	{
		Feature::Install(a_ctx);
		Link().On("refused", [](const json& d, const link::Envelope&) {
			core::log::Warn("ULANA refused this game: {} ({})", d.value("reason", "?"), d.value("detail", ""));
		});
	}

	void Lifecycle::Tick(core::GameClock::time_point)
	{
		if (Link().Running() && Game().IsQuitting()) {
			Link().Stop("game_closing");
		}
	}

	void Lifecycle::Saved(const std::string& a_saveId)
	{
		const auto now = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch());
		Link().Fact("game_saved", core::msg::GameSaved(a_saveId.empty() ? std::string("save") : a_saveId, static_cast<double>(now.count())));
	}

	void Lifecycle::MainMenu() { Link().Stop("main_menu"); }
}
