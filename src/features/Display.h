#pragma once
// SPDX-License-Identifier: MIT
//
// display_mode: whether the game runs in exclusive fullscreen (ULANA's overlay cannot show then), sent a few
// seconds after each connection and session start; the player is warned in game once per game run.

#include "features/Feature.h"

namespace features
{
	class Display final : public Feature
	{
	public:
		const char* Name() const override { return "Display"; }
		core::json Capability() const override { return { { "fullscreen_warning", true } }; }
		void OnSessionStart() override { Schedule(); }
		void OnConnected() override { Schedule(); }
		void Tick(core::GameClock::time_point a_now) override;

	private:
		void Schedule();

		bool _due = false;
		bool _warned = false;
		core::GameClock::time_point _at{};
	};
}
