#pragma once
// SPDX-License-Identifier: MIT
//
// The mod's declarations, in one place: its settings (ULANA shows them in its Game Mod tab and owns their
// values), the event kinds it reports, the actions it performs, and its constants. The game profile's
// mod_settings must equal ModSettingsJson() (checked by the unit tests).

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/Log.h"

namespace core::manifest
{
	constexpr const char* kGameId = "oblivion";
	constexpr const char* kSessionPrefix = "ob";  // session ids: ob + 10 hex digits
	constexpr double kPauseMaxS = 120.0;
	constexpr int kSubtitleMaxChars = 120;

	// Setting ids (ULANA stores each value under mod.<id>: never rename one casually).
	namespace id
	{
		constexpr const char* kAddKey = "add_key";
		constexpr const char* kRemoveKey = "remove_key";
		constexpr const char* kEndKey = "end_key";
		constexpr const char* kAddCompanionsKey = "add_companions_key";
		constexpr const char* kTargetMode = "target_mode";
		constexpr const char* kAddCompanionsRadiusM = "add_companions_radius_m";
		constexpr const char* kAutoStartCompanions = "autostart_companions";
		constexpr const char* kEarshotM = "earshot_m";
		constexpr const char* kGivePowers = "give_powers";
		constexpr const char* kAddDialogues = "add_dialogues";
		constexpr const char* kPositionsHz = "positions_hz";
		constexpr const char* kLipsyncMethod = "lipsync_method";
		constexpr const char* kVanillaDialogueBlacklist = "vanilla_dialogue_blacklist";
		constexpr const char* kDebugLog = "debug_log";
	}

	enum class Type
	{
		kBool,
		kInt,
		kFloat,
		kChoice,
		kText,
		kKey,
	};
	std::string_view TypeName(Type a_type);

	struct Setting
	{
		const char* id;
		Type type;
		const char* label;
		const char* description;
		json default_value;
		std::optional<double> min;
		std::optional<double> max;
		std::optional<double> step;
		std::vector<std::string> options;  // choice only
	};
	const std::vector<Setting>& Settings();
	const Setting* FindSetting(std::string_view a_id);
	// The game profile's "mod_settings" array, as game.json must hold it.
	json ModSettingsJson();

	// An event kind reported as game_event (ULANA shows a switch per kind, react = the suggested default).
	struct EventKind
	{
		const char* kind;
		bool react;
		const char* description;
	};
	const std::vector<EventKind>& EventKinds();

	// The actions the mod performs (each has its actions/<id>.json in the game profile).
	const std::vector<std::string>& Actions();
	namespace kind
	{
		constexpr const char* kCombat = "combat";
		constexpr const char* kParticipantKill = "participant_kill";
		constexpr const char* kParticipantHit = "participant_hit";
		constexpr const char* kParticipantDeath = "participant_death";
		constexpr const char* kLocation = "location";
		constexpr const char* kVanillaDialogue = "vanilla_dialogue";
	}

	// target_mode values.
	constexpr const char* kTargetDialogueFirst = "dialogue_first";
	constexpr const char* kTargetCrosshairOnly = "crosshair_only";
	// lipsync_method values.
	constexpr const char* kLipsyncPhonemes = "phonemes";
	constexpr const char* kLipsyncEnvelope = "envelope";
}
