#pragma once
// SPDX-License-Identifier: MIT
//
// Events other mods send through the game's mod events, forwarded as game_event with "source" (the sending
// mod, else "unknown") and "react". Three event names, the API documented in the README:
//
//   RoleplayEvent                          context for the participants' next line   (react false)
//   RoleplayEventNeedingReaction           the participants answer                   (react true)
//   RoleplayEventNeedingImmediateReaction  ULANA's current reply is interrupted, then they answer
//
// Only while a conversation runs and ULANA's external_events setting is on (dropped otherwise). ULANA's per-kind
// switches do not apply to them.

#include "features/Speech.h"

namespace features
{
	class ExternalEvents final : public Feature
	{
	public:
		explicit ExternalEvents(Speech* a_speech) : _speech(a_speech) {}

		const char* Name() const override { return "ExternalEvents"; }
		core::json Capability() const override { return { { "external_events", true } }; }
		void Install(Context& a_ctx) override;

	private:
		void OnModEvent(const game::ModEvent& a_e);

		Speech* _speech;
	};
}
