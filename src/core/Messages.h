#pragma once
// SPDX-License-Identifier: MIT
//
// One builder per message data the mod sends, and the parsers of the structured messages it receives. The
// plugin and the tests use the same functions; the tests check the builders against the protocol's schemas.
// A parser returns nullopt for a malformed message (the caller logs it and skips it).

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/Facts.h"
#include "core/Space.h"

namespace core::msg
{
	// ---- game -> ULANA ----------------------------------------------------------------------------------
	json CharactersUpdate(const std::vector<Facts>& a_characters);  // exactly one is_player
	// Never a reason: every add is the player's own (a command, an entry point, starting a conversation), and
	// ULANA reports its outcome to the player.
	json AddCharacter(const std::vector<Facts>& a_characters);
	// a_reason: "" for the player's own command (ULANA then reports the outcome), else a roleplay sentence.
	json RemoveCharacter(const std::vector<std::string>& a_who, const std::string& a_reason);
	json EndConversation(const std::string& a_reason);
	json GameSession(const std::string& a_session, bool a_reportsSaves);
	json GameSaved(const std::string& a_saveId, double a_timeMs);
	json GamePaused(bool a_paused);
	json InputState(bool a_allowed, const std::string& a_reason);

	struct Position
	{
		std::string who;
		Vec3 player;                  // relative to the player character's head, player frame, metres
		std::optional<Vec3> camera;   // the same offset in the camera frame
		double distance_m = -1;       // < 0 = not sent
	};
	// reference "camera" when every entry has its camera position, else "player".
	json Positions(const std::vector<Position>& a_entries);

	// a_character "" = world context.
	json ContextUpdate(const std::vector<ContextBlock>& a_blocks, const std::string& a_character = "");
	json GameEvent(const std::string& a_text, const std::string& a_kind);
	// An event another mod sent (a_source: its name, "" = unknown).
	json ExternalGameEvent(const std::string& a_text, const std::string& a_kind, const std::string& a_source, bool a_react);
	json VanillaLine(const std::string& a_speaker, const std::string& a_text, const std::string& a_listener);
	json ActionResult(const std::string& a_action, const std::string& a_actor, bool a_success, const std::string& a_reason);
	json DisplayMode(bool a_exclusiveFullscreen);
	json Target(const std::optional<std::string>& a_who);
	json LineStarted(std::int64_t a_lineId);
	json LineFinished(std::int64_t a_lineId);
	json InterruptSpeech(const std::string& a_reason);

	// ---- ULANA -> game ----------------------------------------------------------------------------------
	struct Envelope
	{
		std::vector<float> values;
		double rate_hz = 0;
	};

	// npc_line, and a voiced player_line (line_id + audio).
	struct Line
	{
		std::int64_t line_id = 0;
		std::string speaker;
		std::string text;
		int part = 1;
		int parts = 1;
		double duration_s = 0;
		std::string audio;      // the staged clip ("" = none)
		Envelope envelope;
		json phonemes;          // as line_phonemes, or null
		bool has_line_id = false;
	};
	std::optional<Line> ParseNpcLine(const json& a_data);
	// Any player_line (has_line_id false: a text-only line).
	std::optional<Line> ParsePlayerLine(const json& a_data);

	struct LinePhonemes
	{
		std::int64_t line_id = 0;
		std::string file;    // "" = none
		std::string reason;  // no_model / failed / late when there is no file
	};
	// line_phonemes data, or a line's "phonemes" object (a_lineId given).
	std::optional<LinePhonemes> ParseLinePhonemes(const json& a_data, std::optional<std::int64_t> a_lineId = std::nullopt);

	struct ActionRequest
	{
		std::string action;
		std::string actor;
	};
	std::optional<ActionRequest> ParseAction(const json& a_data);

	struct Notification
	{
		std::string severity;
		std::string text;
	};
	std::optional<Notification> ParseNotification(const json& a_data);

	struct Result
	{
		std::string code;
		std::vector<std::pair<std::string, std::string>> items;  // who, code
	};
	Result ParseResult(const json& a_data);
}
