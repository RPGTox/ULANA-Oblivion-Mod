#pragma once
// SPDX-License-Identifier: MIT
//
// The game's own dialogue: the lines characters say (read where the engine starts a spoken response), and the
// subtitle field the engine shows them in, which also shows ULANA's lines.

#include <cstdint>
#include <string>
#include <vector>

namespace game::Dialogue
{
	struct Line
	{
		std::uint32_t speaker = 0;   // form id
		std::string text;            // UTF-8
		std::uint32_t listener = 0;  // the player when the speaker answers in the dialogue menu
		std::string choice;          // the player's topic this line answers ("" = none)
	};

	// A click on one of ULANA.esp's own topics in the dialogue menu (their answers are not forwarded as lines).
	struct Click
	{
		std::uint32_t speaker = 0;  // the character the player talks to
		std::string text;           // the topic as shown, UTF-8
	};

	bool Install();             // false: the engine code is not the expected one (nothing is patched)
	void SetOwnTopics(const std::vector<std::string>& a_textsUtf8);
	std::vector<Click> DrainClicks();
	std::vector<Line> Drain();  // the lines said since the last call, in order (main thread)
	void Clear();

	void ShowSubtitle(const std::string& a_speaker, const std::string& a_text);
	void HideSubtitle();
}
