#pragma once
// SPDX-License-Identifier: MIT
//
// Setting autostart_companions (off by default): after a save is loaded, a conversation starts by itself with
// every follower within the Add Followers radius, once per load. It waits until the game runs (and a few seconds
// more, so the followers are in place), ULANA is connected (its welcome carries the setting) and the player can
// talk. If ULANA connects long after the load, or a conversation already runs, nothing happens. Like the player's
// own Add Followers to Conversation, the request carries no reason.

#include <optional>

#include "features/Commands.h"

namespace features
{
	class AutoStart final : public Feature
	{
	public:
		static constexpr auto kSettle = std::chrono::seconds(3);     // after the game runs
		static constexpr auto kWaitUlana = std::chrono::seconds(60);  // not connected by then: no start for this load

		explicit AutoStart(Commands& a_commands) : _commands(a_commands) {}

		const char* Name() const override { return "AutoStart"; }
		void OnSessionStart() override;
		void Tick(core::GameClock::time_point a_now) override;

	private:
		void Drop(const char* a_why);

		Commands& _commands;
		bool _armed = false;
		std::optional<core::GameClock::time_point> _runningAt;
	};
}
