#pragma once
// SPDX-License-Identifier: MIT
//
// Experimental: lines said in the game's own dialogues, sent as vanilla_line { speaker, text, listener? } so
// ULANA adds them to the conversation without voicing them. Only a participant's lines, and the player's choices
// in the dialogue menu with a participant. Turned on by the "vanilla_dialogue" event switch; a line containing an
// entry of the vanilla_dialogue_blacklist setting is never sent.

#include "features/Feature.h"

namespace features
{
	class VanillaLines final : public Feature
	{
	public:
		const char* Name() const override { return "VanillaLines"; }
		core::json Capability() const override { return { { "vanilla_lines", true } }; }
		void Install(Context& a_ctx) override;

	private:
		void OnLine(const game::VanillaLine& a_line);
		std::string AddressOf(game::ActorId a_actor);
		void Send(const std::string& a_speaker, const std::string& a_text, const std::string& a_listener);
	};
}
