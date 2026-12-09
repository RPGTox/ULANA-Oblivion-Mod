#pragma once
// SPDX-License-Identifier: MIT
//
// Oblivion only: ULANA.esp's two lines in the game's dialogue menu, "Let's talk. (Add to ULANA conversation)" and
// "That will be all. (Remove from ULANA conversation)", shown while the setting add_dialogues is on. Their
// conditions read the global ULANAAddDialogues and the faction ULANAParticipantFaction, which this module keeps in
// line with the setting and the participants; it also makes the player know both topics. The click itself is read
// by the adapter (game/Dialogue), which runs Add or Remove on the character.

#include <unordered_map>

#include "features/Feature.h"

namespace game
{
	class DialogueTopics final : public features::Feature
	{
	public:
		const char* Name() const override { return "DialogueTopics"; }
		void Install(features::Context& a_ctx) override;
		void OnSessionStart() override;
		void Tick(core::GameClock::time_point a_now) override;

	private:
		void ApplySetting();

		std::unordered_map<std::uint32_t, bool> _inFaction;  // as last set by this module, per actor
		bool _topicsGiven = false;
		core::GameClock::time_point _next{};
	};
}
