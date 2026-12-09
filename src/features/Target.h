#pragma once
// SPDX-License-Identifier: MIT
//
// get_target -> target: the character the player targets now (the setting target_mode decides between the
// vanilla dialogue's speaker and the crosshair), or null.

#include "features/Feature.h"

namespace features
{
	class Target final : public Feature
	{
	public:
		const char* Name() const override { return "Target"; }
		core::json Capability() const override { return { { "target_query", true } }; }
		void Install(Context& a_ctx) override;
	};
}
