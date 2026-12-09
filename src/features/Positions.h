#pragma once
// SPDX-License-Identifier: MIT
//
// positions: where each participant is, relative to the player character's head, in the player frame and the
// camera frame (the camera's horizontal direction), positions_hz times a second while a conversation runs.
// Coalesced by the link.

#include "features/Feature.h"

namespace features
{
	class Positions final : public Feature
	{
	public:
		const char* Name() const override { return "Positions"; }
		core::json Capability() const override { return { { "positions", { { "camera", true }, { "reference", "camera" } } } }; }
		void Tick(core::GameClock::time_point a_now) override;

	private:
		core::GameClock::time_point _next{};
	};
}
