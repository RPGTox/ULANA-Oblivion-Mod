// SPDX-License-Identifier: MIT
#include "core/Manifest.h"

namespace core::manifest
{
	std::string_view TypeName(Type a_type)
	{
		switch (a_type) {
		case Type::kBool: return "bool";
		case Type::kInt: return "int";
		case Type::kFloat: return "float";
		case Type::kChoice: return "choice";
		case Type::kText: return "text";
		case Type::kKey: return "key";
		}
		return "text";
	}

	const std::vector<Setting>& Settings()
	{
		// Keys are not assigned by default: the player picks them in ULANA's Game Mod tab (the lesser powers work
		// meanwhile).
		static const std::vector<Setting> list{
			{ id::kAddKey, Type::kKey, "Add to Conversation",
				"Start a conversation with the target, or bring them into the current one.", "" },
			{ id::kRemoveKey, Type::kKey, "Remove from Conversation",
				"Remove the target from the current conversation. If the target is the last participant, ends the conversation.",
				"" },
			{ id::kEndKey, Type::kKey, "End Conversation", "End the conversation.", "" },
			{ id::kAddCompanionsKey, Type::kKey, "Add Companions to Conversation",
				"Start a conversation with every companion close by, or bring them into the current one.", "" },
			{ id::kTargetMode, Type::kChoice, "Target",
				"dialogue_first: the character you are talking to in the game's dialogue when there is one, else the one "
				"under the crosshair. crosshair_only: always the character under the crosshair.",
				kTargetDialogueFirst, std::nullopt, std::nullopt, std::nullopt, { kTargetDialogueFirst, kTargetCrosshairOnly } },
			{ id::kAddCompanionsRadiusM, Type::kFloat, "Add companions radius (m)",
				"Companions farther than this are not added by Add Companions to Conversation.", 50.0, 5.0, 200.0, 5.0 },
			{ id::kAutoStartCompanions, Type::kBool, "Automatically start a conversation with Followers on load",
				"After a game is loaded, start a conversation with every companion close by.", false },
			{ id::kEarshotM, Type::kFloat, "Earshot (m)",
				"A participant farther than this from the player leaves the conversation (out of earshot). 0 turns "
				"this off.",
				100.0, 0.0, 200.0, 5.0 },
			{ id::kGivePowers, Type::kBool, "Give ULANA lesser powers",
				"Give the player the four ULANA commands as lesser powers (ULANA: Add to conversation, ULANA: Remove from "
				"conversation, ULANA: End conversation, ULANA: Add Companions to Conversation). Needs ULANA.esp active.",
				true },
			{ id::kAddDialogues, Type::kBool, "Add ULANA dialogues",
				"Adds two lines to the dialogue of every character you can talk to: \"Let's talk. (Add to ULANA "
				"conversation)\" and \"That will be all. (Remove from ULANA conversation)\". Needs ULANA.esp active.",
				true },
			{ id::kPositionsHz, Type::kInt, "Position updates per second",
				"How often the speakers' positions go to ULANA during a conversation.", 8, 5.0, 10.0, 1.0 },
			{ id::kLipsyncMethod, Type::kChoice, "Lip sync",
				"phonemes: the mouth follows the words, from ULANA's phoneme timings of each line. A line without "
				"timings (a language without aligner data) uses the envelope. envelope: the mouth only follows the "
				"loudness of the voice.",
				kLipsyncPhonemes, std::nullopt, std::nullopt, std::nullopt, { kLipsyncPhonemes, kLipsyncEnvelope } },
			{ id::kVanillaDialogueBlacklist, Type::kText, "Vanilla dialogue blacklist",
				"Lines of the game's own dialogues that are never sent to ULANA (game event vanilla_dialogue): texts "
				"separated by semicolons (;). A line containing one of them is left out (case ignored). Empty: every "
				"line is sent.",
				"" },
			{ id::kDebugLog, Type::kBool, "Debug log",
				"Write more detail to the plugin's log (Documents/My Games/Oblivion/ULANA/ULANA.log).", false },
		};
		return list;
	}

	const Setting* FindSetting(std::string_view a_id)
	{
		for (const auto& s : Settings()) {
			if (a_id == s.id) return &s;
		}
		return nullptr;
	}

	json ModSettingsJson()
	{
		json out = json::array();
		for (const auto& s : Settings()) {
			json o = json::object();
			o["id"] = s.id;
			o["type"] = TypeName(s.type);
			o["label"] = s.label;
			o["description"] = s.description;
			o["default"] = s.default_value;
			if (s.min) o["min"] = s.type == Type::kInt ? json(static_cast<int>(*s.min)) : json(*s.min);
			if (s.max) o["max"] = s.type == Type::kInt ? json(static_cast<int>(*s.max)) : json(*s.max);
			if (s.step) o["step"] = s.type == Type::kInt ? json(static_cast<int>(*s.step)) : json(*s.step);
			if (!s.options.empty()) o["options"] = s.options;
			out.push_back(std::move(o));
		}
		return out;
	}

	const std::vector<EventKind>& EventKinds()
	{
		static const std::vector<EventKind> list{
			{ kind::kParticipantDeath, true, "A participant dies and leaves the conversation." },
			{ kind::kParticipantKill, false,
				"Your character or a participant kills someone who is not a participant (a participant's death is told by "
				"participant_death)." },
			{ kind::kParticipantHit, false,
				"Your character or a participant is hurt in a fight (at most once every 5 seconds per character)." },
			{ kind::kCombat, true, "A participant starts or stops fighting." },
			{ kind::kLocation, false, "Your character arrives in a new place (a city, a dungeon, a building)." },
			{ kind::kVanillaDialogue, false,
				"Experimental: lines a participant says in the game's own dialogues (the dialogue menu, greetings, "
				"conversations), and your character's choices in the dialogue menu, are added to the conversation." },
		};
		return list;
	}

	const std::vector<std::string>& Actions()
	{
		static const std::vector<std::string> list{ "follow", "stop_following", "offended", "forgiven" };
		return list;
	}
}
