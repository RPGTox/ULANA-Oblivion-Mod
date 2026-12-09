#pragma once
// SPDX-License-Identifier: MIT
//
// ULANA's action requests -> the game (through GameAdapter::PerformAction) -> action_result. Only the
// manifest's actions are declared, and only those ULANA enables run. A failure gets a roleplay reason; the
// technical detail goes to the log.

#include "features/Feature.h"

namespace features
{
	class Actions final : public Feature
	{
	public:
		const char* Name() const override { return "Actions"; }
		core::json Capability() const override;
		void Install(Context& a_ctx) override;

	private:
		void OnAction(const core::json& a_data, const link::Envelope& a_env);
	};
}
