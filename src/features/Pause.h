#pragma once
// SPDX-License-Identifier: MIT
//
// ULANA's pause (its text box or overlay panels are open): the game's time stops as in a menu that pauses it.
// The SDK always undoes it: connection lost, ULANA silent, max_s, Link::Stop.

#include "features/Feature.h"

namespace features
{
	class Pause final : public Feature
	{
	public:
		const char* Name() const override { return "Pause"; }
		core::json Capability() const override;
		void Install(Context& a_ctx) override;
	};
}
