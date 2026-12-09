#pragma once
// SPDX-License-Identifier: MIT
//
// Character facts as ULANA receives them (characters_update, add_character, player_changed.new), their JSON,
// and the game text helpers they need (UTF-8, names, form ids).

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/Log.h"

namespace core
{
	// A context block ULANA keeps for a character ("ttl": "line" or "conversation").
	struct ContextBlock
	{
		std::string key;
		std::string text;
		std::optional<int> priority;
		std::string ttl;  // "" = not sent
	};

	struct Facts
	{
		std::string name;    // the name the player sees (sanitized); "" = the character cannot take part
		std::string gender;  // male / female / other
		std::string unique_id;
		std::string template_id;
		std::string race;
		std::string voice_hint;
		bool is_player = false;
		bool follower = false;  // the game's own state, not sent (the protocol has no flags)
		double distance_m = -1;  // < 0 = not sent
		std::string trust;       // "" = not sent; else stranger / acquaintance / friend / close_friend / lover / enemy
		std::vector<ContextBlock> context;
	};

	// What a character has equipped, by kind: names the player sees, each once.
	struct Equipment
	{
		std::vector<std::string> worn;     // armour, shields, clothing, jewellery
		std::vector<std::string> wielded;  // weapons, arrows
		std::vector<std::string> held;     // torches
	};

	// The "equipment" character context key (capabilities.context.characters).
	inline constexpr const char* kEquipmentKey = "equipment";
	// "Wearing: Elven Cuirass, Leather Boots. Wielding: Steel Longsword." ("" when nothing is equipped).
	std::string EquipmentText(const Equipment& a_equipment);

	json ToJson(const Facts& a_facts);
	// The blocks as the protocol's array (a block without a key is left out; an empty text is kept: it removes).
	json ToJson(const std::vector<ContextBlock>& a_blocks);
	// True for the six trust values of the protocol.
	bool ValidTrust(std::string_view a_trust);

	// Game strings as UTF-8: kept as they are when they are valid UTF-8, else read as Windows-1252 (the English
	// game's and many mods' encoding) and converted. Never throws.
	std::string ToUtf8(std::string_view a_text);
	// Removes \ / : * ? " < > | and control characters, trims spaces, caps at 100 characters on a code point
	// boundary. "" when nothing is left.
	std::string SanitizeName(std::string_view a_name);
	// "087750": a form id without its load-order prefix (6 hex digits).
	std::string LocalFormId(std::uint32_t a_formId);
}
