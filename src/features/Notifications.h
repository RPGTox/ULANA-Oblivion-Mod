#pragma once
// SPDX-License-Identifier: MIT
//
// ULANA's notifications, shown in game as they arrive (the outcome of the player's commands among them).

#include "features/Feature.h"

namespace features
{
	class Notifications final : public Feature
	{
	public:
		const char* Name() const override { return "Notifications"; }
		core::json Capability() const override { return { { "notifications", true } }; }
		void Install(Context& a_ctx) override;
	};
}
