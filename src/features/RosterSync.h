#pragma once
// SPDX-License-Identifier: MIT
//
// Keeps core::Roster in line with ULANA's conversation messages (conversation_started, character_added,
// character_removed, conversation_ended). Sends nothing. The roster is emptied when the link goes down or the
// session ends: a restarted ULANA describes its conversation again.

#include "features/Feature.h"

namespace features
{
	class RosterSync final : public Feature
	{
	public:
		const char* Name() const override { return "RosterSync"; }
		void Install(Context& a_ctx) override;
		void OnSessionEnd() override { Roster().Ended(); }
		void OnDisconnected() override { Roster().Ended(); }
	};
}
