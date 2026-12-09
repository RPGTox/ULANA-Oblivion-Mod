// SPDX-License-Identifier: MIT
//
// Unit tests of the game-free code (src/core, src/link/State). No game, no network.
//   unit_tests.exe                       runs every test; exit code 0 = all passed
//   unit_tests.exe --print-mod-settings  prints the manifest's mod_settings (for profile/oblivion/game.json)

#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <string>
#include <vector>

#include "core/Address.h"
#include "core/Clock.h"
#include "core/Facts.h"
#include "core/Keys.h"
#include "core/LipTrack.h"
#include "core/Manifest.h"
#include "core/Messages.h"
#include "core/Roster.h"
#include "core/Session.h"
#include "core/Settings.h"
#include "core/Space.h"
#include "core/Texts.h"
#include "core/Wav.h"
#include "core/WorldContext.h"
#include "link/State.h"
#include "SchemaCheck.h"

using core::json;
using namespace std::literals;
namespace fs = std::filesystem;
namespace manifest = core::manifest;

namespace
{
	int g_failed = 0;
	int g_checks = 0;
	const char* g_test = "";

	void Check(bool a_ok, const std::string& a_what)
	{
		++g_checks;
		if (!a_ok) {
			++g_failed;
			std::printf("FAIL [%s] %s\n", g_test, a_what.c_str());
		}
	}

	template <class A, class B>
	void Equal(const A& a_got, const B& a_want, const std::string& a_what)
	{
		Check(a_got == a_want, a_what);
	}

	fs::path Source(const char* a_rel) { return fs::path(ULANA_SOURCE_DIR) / a_rel; }

	json ReadJson(const fs::path& a_path)
	{
		std::ifstream in(a_path, std::ios::binary);
		return json::parse(in, nullptr, false);
	}

	std::string ReadText(const fs::path& a_path)
	{
		std::ifstream in(a_path, std::ios::binary);
		return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
	}

	// ---- tests ----

	void SessionIds()
	{
		const auto id = core::MakeSessionId("ob", 0x123456789AULL);
		Equal(id, std::string("ob123456789a"), "session id format");
		Check(core::ValidSessionId(id, "ob"), "valid session id");
		Check(!core::ValidSessionId("ob12", "ob"), "short id is invalid");
		Check(core::NewSessionId("ob") != core::NewSessionId("ob"), "new ids differ");
		Check(core::ValidSessionId(core::NewSessionId("ob"), "ob"), "new id is valid");
		Equal(std::string(manifest::kSessionPrefix), std::string("ob"), "the mod's prefix");
	}

	void Utf8AndNames()
	{
		Equal(core::ToUtf8("caf\xE9"), std::string("caf\xC3\xA9"), "cp1252 to UTF-8");
		Equal(core::ToUtf8("caf\xC3\xA9"), std::string("caf\xC3\xA9"), "UTF-8 kept");
		Equal(core::SanitizeName("  Lucien \n"), std::string("Lucien"), "name trimmed");
		Equal(core::SanitizeName(std::string(150, 'a')).size(), std::size_t(100), "name cut to 100 code points");
		// Oblivion's form ids: the load-order byte is left out (the same character in any load order).
		Equal(core::LocalFormId(0x0300A2C9), std::string("00A2C9"), "form id without its plugin byte");
		Equal(core::LocalFormId(0x0000A2C9), core::LocalFormId(0x0700A2C9), "form id the same in any load order");
	}

	void Keys()
	{
		const auto k = core::ParseKey("Shift+KeyG");
		Check(k && k->shift && !k->ctrl && !k->altGr && k->code == 0x22, "Shift+KeyG");
		const auto g = core::ParseKey("AltGr+KeyE");
		Check(g && g->altGr && !g->alt && !g->ctrl && g->code == 0x12, "AltGr+KeyE");
		const auto c = core::ParseKey("Ctrl+Alt+F5");
		Check(c && c->ctrl && c->alt && !c->altGr, "Ctrl+Alt+F5");
		Check(!core::ParseKey("").has_value(), "empty key is unbound");
		Check(!core::ParseKey("NoSuchKey").has_value(), "unknown key");
		// A held modifier the binding does not name does not stop it; the most specific binding scores highest.
		const auto altGrL = *core::ParseKey("AltGr+KeyL");
		const auto plainL = *core::ParseKey("KeyL");
		auto pressed = altGrL;
		pressed.shift = true;  // a Shift held down by something else
		Check(core::MatchScore(altGrL, pressed) == 1, "AltGr+L fires with an extra Shift held");
		Check(core::MatchScore(plainL, pressed) == 0, "L also matches, less specifically");
		Check(core::MatchScore(altGrL, plainL) < 0, "AltGr+L needs AltGr");
		Check(core::MatchScore(*core::ParseKey("KeyK"), pressed) < 0, "another main key never matches");
		Check(core::MatchScore(*core::ParseKey("Shift+KeyL"), plainL) < 0, "Shift+L needs Shift");
		// Every key is unassigned until the player picks one.
		for (const auto& s : manifest::Settings()) {
			if (s.type != manifest::Type::kKey) continue;
			Equal(s.default_value.get<std::string>(), std::string(), std::string(s.id) + " is unassigned by default");
		}
	}

	void ManifestMatchesProfile()
	{
		const auto game = ReadJson(Source("profile/oblivion/game.json"));
		Check(game.is_object(), "game.json parses");
		Equal(game.value("id", ""), std::string(manifest::kGameId), "game id");
		Check(game["mod_settings"] == manifest::ModSettingsJson(), "game.json mod_settings equal the manifest's");
		// Every declared action has its profile file, and the reverse.
		std::set<std::string> files;
		for (const auto& f : fs::directory_iterator(Source("profile/oblivion/actions"))) {
			const auto a = ReadJson(f.path());
			files.insert(a.value("identifier", ""));
			Equal(a.value("identifier", "") + ".json", f.path().filename().string(), "action file named by its identifier");
		}
		std::set<std::string> declared(manifest::Actions().begin(), manifest::Actions().end());
		Check(files == declared, "actions/*.json match the declared actions");
		Check(manifest::FindSetting("autostart_companions") != nullptr, "autostart_companions");
		Equal(manifest::FindSetting("autostart_companions")->default_value.get<bool>(), false, "autostart off by default");
		// Shared setting ids and defaults.
		auto def = [](const char* id) { return manifest::FindSetting(id)->default_value; };
		Equal(def(manifest::id::kAddCompanionsRadiusM).get<double>(), 50.0, "add_companions_radius_m default");
		Equal(def(manifest::id::kEarshotM).get<double>(), 100.0, "earshot_m default");
		Equal(*manifest::FindSetting(manifest::id::kEarshotM)->min, 0.0, "earshot_m can be 0 (off)");
		Check(manifest::FindSetting("show_refusals") == nullptr, "no show_refusals");
	}

	void SettingsCoerce()
	{
		core::Settings s;
		std::vector<std::string> notified;
		s.OnChanged([&](const std::vector<std::string>& c) { notified = c; });
		Equal(s.Text(manifest::id::kAddKey), std::string(), "add_key default (unassigned)");
		auto changed = s.Assign(json{ { "earshot_m", 500 }, { "target_mode", "nonsense" }, { "add_key", "KeyJ" } });
		Equal(s.Float(manifest::id::kEarshotM), 200.0, "earshot clamped");
		Equal(s.Text(manifest::id::kTargetMode), std::string(manifest::kTargetDialogueFirst), "bad choice ignored");
		Equal(s.Text(manifest::id::kAddKey), std::string("KeyJ"), "key applied");
		Check(notified == changed && !changed.empty(), "listener told the changes");
		changed = s.Assign(json::object());
		Equal(s.Text(manifest::id::kAddKey), std::string(), "a welcome without the value: back to the default");
		Equal(s.Float(manifest::id::kEarshotM), 100.0, "earshot back to default");
	}

	void RosterAndAddress()
	{
		core::Roster r;
		r.Started(json::array({ "Lydia", "00012345" }));
		Check(r.Running(), "running");
		core::Facts f;
		f.name = "Lydia";
		f.unique_id = "000A2C94";
		Equal(core::Who(f), std::string("000A2C94"), "who = unique id");
		Check(r.Contains(f), "contains by name");
		Equal(r.AddressesOf(f).front(), std::string("Lydia"), "name first");
		r.Removed("Lydia");
		Check(!r.Contains(f), "removed");
		r.RememberName("00012345", "Faendal");
		Equal(r.NameOf("00012345"), std::string("Faendal"), "remembered name");
		r.Ended();
		Check(!r.Running() && r.All().empty(), "ended");
	}

	void Texts()
	{
		using namespace core::texts;
		Equal(Killed("Lydia", "a bandit"), std::string("Lydia was killed by a bandit."), "killed");
		Equal(Killed("Lydia", ""), std::string("Lydia died."), "died without killer");
		Equal(OutOfEarshot("Lydia"), std::string("Lydia is out of earshot."), "earshot");
		Equal(core::EquipmentText({ { "Elven Cuirass", "Leather Boots" }, { "Steel Longsword" }, { "Torch" } }),
			std::string("Wearing: Elven Cuirass, Leather Boots. Wielding: Steel Longsword. Holding: Torch."), "equipment text");
		Equal(core::EquipmentText({ {}, { "Iron Mace" }, {} }), std::string("Wielding: Iron Mace."), "equipment: one kind");
		Equal(core::EquipmentText({}), std::string(), "equipment: nothing");
		// Roleplay sentences: a capital first, a full stop last.
		for (const auto& t : { Killed("A", "B"), Died("A"), OutOfEarshot("A"), HasLeft("A") }) {
			Check(!t.empty() && std::isupper(static_cast<unsigned char>(t.front())) && t.back() == '.', "roleplay sentence: " + t);
		}
	}

	void MessagesBuild()
	{
		core::Facts p;
		p.name = "Dovahkiin";
		p.gender = "male";
		p.is_player = true;
		core::Facts n;
		n.name = "Lydia";
		n.gender = "female";
		n.unique_id = "000A2C94";
		n.follower = true;
		n.context.push_back({ core::kEquipmentKey, "", std::nullopt, "" });
		const auto add = core::msg::AddCharacter({ n });
		Check(!add["characters"][0].contains("flags") && !add["characters"][0].contains("follower"), "no flags sent");
		Equal(add["characters"][0]["context"][0]["key"].get<std::string>(), std::string("equipment"), "equipment block sent");
		Equal(add["characters"][0]["context"][0]["text"].get<std::string>(), std::string(), "empty equipment: removes the block");
		Check(!add.contains("reason"), "add_character never carries a reason");
		Equal(add["characters"][0]["name"].get<std::string>(), std::string("Lydia"), "add_character character");
		Check(!core::msg::RemoveCharacter({ "Lydia" }, "").contains("reason"), "the player's remove: no reason");
		Equal(core::msg::RemoveCharacter({ "Lydia" }, "Lydia has left.")["reason"].get<std::string>(), std::string("Lydia has left."), "game's remove: reason");
		Check(core::msg::EndConversation("") == json::object(), "the player's end: {}");
		Check(!core::msg::InputState(true, "menu").contains("reason"), "allowed input has no reason");
		core::msg::Position a{ "Lydia", { 1, 2, 3 }, core::Vec3{ 1, 2, 3 }, 3.7 };
		core::msg::Position b{ "Faendal", { 1, 2, 3 }, std::nullopt, -1 };
		Equal(core::msg::Positions({ a })["reference"].get<std::string>(), std::string("camera"), "all camera: camera");
		Equal(core::msg::Positions({ a, b })["reference"].get<std::string>(), std::string("player"), "one without camera: player");
		Check(core::msg::Target(std::nullopt)["who"].is_null(), "no target: null");
	}

	// Every builder's output against ULANA's protocol schemas (ULANA_SCHEMAS, else ULANA_REPO's protocol/schemas).
	// Skipped, with a notice, when the schemas are not on this machine.
	void MessagesMatchSchemas()
	{
		fs::path dir;
		if (const char* env = std::getenv("ULANA_SCHEMAS")) dir = env;
		else if (const char* repo = std::getenv("ULANA_REPO")) dir = fs::path(repo) / "protocol" / "schemas";
		if (dir.empty() || !fs::is_directory(dir)) {
			std::printf("SKIP schemas not found (set ULANA_SCHEMAS or ULANA_REPO)\n");
			return;
		}
		auto check = [&](const char* type, const json& data) {
			const auto s = ReadJson(dir / (std::string(type) + ".schema.json"));
			Check(s.is_object(), std::string(type) + ".schema.json readable");
			if (!s.is_object()) return;
			const auto error = schema::Check(data, s, s);
			Check(error.empty(), std::string(type) + " " + core::Dump(data) + ": " + error);
		};
		{
			// The checker itself rejects a wrong message.
			const auto s = ReadJson(dir / "add_character.schema.json");
			Check(!schema::Check(json{ { "characters", { { { "name", "Lydia" }, { "gender", "x" } } } } }, s, s).empty(), "a bad gender is rejected");
			Check(!schema::Check(json{ { "characters", json::array() } }, s, s).empty(), "an empty list is rejected");
		}
		core::Facts p;
		p.name = "Dovahkiin";
		p.gender = "male";
		p.race = "Nord";
		p.is_player = true;
		core::Facts n;
		n.name = "Lydia";
		n.gender = "female";
		n.unique_id = "000A2C94";
		n.template_id = "000A2C8E";
		n.voice_hint = "Imperial female";
		n.follower = true;
		n.distance_m = 3.25;
		n.context.push_back({ core::kEquipmentKey, core::EquipmentText({ { "Steel Cuirass" }, { "Steel Longsword" }, {} }), std::nullopt, "" });
		check("characters_update", core::msg::CharactersUpdate({ p, n }));
		check("context_update", json{ { "blocks", json::array() } });
		check("context_update", core::msg::ContextUpdate({ core::WorldBlock(core::kLocationKey, "Chorrol"),
			core::WorldBlock(core::kTimeKey, core::TimeText(21.25)), core::WorldBlock(core::kWeatherKey, "It is snowing.") }));
		check("context_update", core::msg::ContextUpdate({ core::WorldBlock(core::kWeatherKey, "") }));
		check("context_update", core::msg::ContextUpdate({ { core::kEquipmentKey, "Wearing: Robe.", std::nullopt, "" } }, "Lucien"));
		check("add_character", core::msg::AddCharacter({ n }));
		check("remove_character", core::msg::RemoveCharacter({ "000A2C94" }, ""));
		check("remove_character", core::msg::RemoveCharacter({ "Lydia" }, core::texts::OutOfEarshot("Lydia")));
		check("end_conversation", core::msg::EndConversation(""));
		check("end_conversation", core::msg::EndConversation(core::texts::Died("Dovahkiin")));
		check("game_session", core::msg::GameSession(core::NewSessionId(manifest::kSessionPrefix), true));
		check("game_saved", core::msg::GameSaved("Save 3", 1.0e12));
		check("game_paused", core::msg::GamePaused(true));
		check("input_state", core::msg::InputState(false, "menu"));
		check("input_state", core::msg::InputState(true, ""));
		check("positions", core::msg::Positions({ { "Lydia", { 1, 0.5, 2 }, core::Vec3{ 0.2, 0.5, 2.2 }, 2.3 } }));
		check("positions", core::msg::Positions({ { "Lydia", { 1, 0.5, 2 }, std::nullopt, -1 } }));
		for (const auto& e : manifest::EventKinds()) check("game_event", core::msg::GameEvent("Lydia hits a bandit.", e.kind));
		check("display_mode", core::msg::DisplayMode(false));
		auto target = core::msg::Target(std::string("000A2C94"));
		target["reply_to"] = "u_000001";
		check("target", target);
		check("line_started", core::msg::LineStarted(3));
		check("line_finished", core::msg::LineFinished(3));
		check("interrupt_speech", core::msg::InterruptSpeech(""));
	}

	void WorldContextBlocks()
	{
		Check(core::TimeText(21.25) == "21:15", "time 21:15");
		Check(core::TimeText(0) == "00:00", "time midnight");
		Check(core::TimeText(23.9999) == "23:59", "time just before midnight");
		Check(core::TimeText(-1).empty() && core::WholeHour(-1) == -1, "unknown hour");
		Check(core::WholeHour(14.99) == 14, "whole hour");
		// Oblivion.esm's weathers (classification, lightning frequency, day far fog).
		Check(core::WeatherText(0x01, 255, 170000) == "The sky is clear.", "Clear");
		Check(core::WeatherText(0x02, 255, 150000) == "The sky is cloudy.", "Cloudy");
		Check(core::WeatherText(0x02, 255, 4096) == "It is foggy.", "Fog");
		Check(core::WeatherText(0x04, 255, 10000) == "It is raining.", "Rain");
		Check(core::WeatherText(0x04, 188, 6000) == "A thunderstorm rages.", "Thunderstorm");
		Check(core::WeatherText(0x08, 255, 12000) == "It is snowing.", "Snow");
		Check(core::WeatherText(0xC1, 50, 150000) == "The sky is clear.", "flags above the four classes ignored");
		Check(core::WeatherText(0x00, 132, 10000) == "A red storm darkens the sky.", "Oblivion storm");
		Check(core::WeatherText(0x00, 255, 10000).empty(), "no class, no lightning: nothing");

		const auto d = core::msg::ContextUpdate({ core::WorldBlock(core::kLocationKey, "Chorrol"),
			core::WorldBlock(core::kTimeKey, core::TimeText(14.5)), core::WorldBlock(core::kWeatherKey, "") });
		Check(!d.contains("character"), "world context has no character");
		const auto& b = d["blocks"];
		Check(b.size() == 3 && b[0]["key"] == "location" && b[0]["text"] == "Chorrol" && b[0]["priority"] == 90, "location block");
		Check(b[1]["key"] == "time" && b[1]["text"] == "14:30" && b[1]["priority"] == 80, "time block");
		Check(b[2]["key"] == "weather" && b[2]["text"] == "" && b[2]["priority"] == 60, "an empty weather removes the block");
		for (const auto& x : b) Check(x["ttl"] == "conversation", "ttl conversation");

		// capabilities.context.world: exactly the three reserved keys, each with a description.
		const auto w = core::WorldDeclaration();
		Check(w.size() == 3 && w[0]["key"] == "location" && w[1]["key"] == "time" && w[2]["key"] == "weather", "world keys declared");
		for (const auto& x : w) Check(!x.value("description", std::string()).empty(), "world key described");
	}

	void MessagesParse()
	{
		const auto l = core::msg::ParseNpcLine(json{ { "line_id", 7 }, { "speaker", "Lydia" }, { "text", "Hi" }, { "part", 1 }, { "parts", 2 },
			{ "envelope", { { "rate_hz", 50 }, { "values", { 0.1, 0.5 } } } } });
		Check(l && l->line_id == 7 && l->parts == 2 && l->envelope.values.size() == 2, "npc_line parsed");
		Check(!core::msg::ParseNpcLine(json{ { "speaker", "Lydia" } }), "npc_line without line_id rejected");
		const auto pl = core::msg::ParsePlayerLine(json{ { "speaker", "Me" }, { "text", "Hi" } });
		Check(pl && !pl->has_line_id, "text-only player_line");
		const auto ph = core::msg::ParseLinePhonemes(json{ { "line_id", 3 }, { "reason", "late" } });
		Check(ph && ph->file.empty() && ph->reason == "late", "line_phonemes reason");
		Check(!core::msg::ParseAction(json{ { "action", "follow" } }), "action without actor rejected");
		const auto act = core::msg::ParseAction(json{ { "action", "follow" }, { "actor", "Lucien" } });
		Check(act && act->action == "follow" && act->actor == "Lucien", "action parsed");
		const auto ext = core::msg::ExternalGameEvent("A bell tolls.", "RoleplayEvent", "", false);
		Equal(ext.value("source", ""), std::string("unknown"), "external event without source: unknown");
		const auto res = core::msg::ActionResult("follow", "Lucien", false, "Lucien cannot do that now.");
		Check(res.value("success", true) == false && res.contains("reason"), "action_result with reason");
		Check(!core::msg::VanillaLine("Lucien", "Hail.", "").contains("listener"), "vanilla_line without listener");
		const auto r = core::msg::ParseResult(json{ { "code", "done" }, { "items", { { { "who", "Lydia" }, { "code", "done" } } } } });
		Check(r.code == "done" && r.items.size() == 1, "result parsed");
	}

	void LinkState()
	{
		link::State s;
		s.Welcome(json{ { "tracked_events", { { "combat", true } } }, { "enabled_actions", { "follow" } }, { "mod_settings", { { "earshot_m", 0 } } } });
		Check(s.Tracked("combat") && !s.Tracked("location"), "tracked events (missing = off)");
		Check(s.ActionEnabled("follow") && !s.ActionEnabled("offended"), "enabled actions");
		Check(s.ExternalEvents(), "external events default on");
		Equal(s.GameSubtitles(), std::string("game_only"), "subtitles default");
		s.Changed(json{ { "external_events", false }, { "game_subtitles", "overlay_only" } });
		Check(!s.ExternalEvents() && s.GameSubtitles() == "overlay_only", "external events and subtitles changed");
		s.Changed(json{ { "tracked_events", { { "location", true } } }, { "mod_settings", { { "positions_hz", 2 } } } });
		Check(s.Tracked("location") && s.ModSettings().contains("positions_hz"), "settings_changed merged");
		Check(s.Tracked("combat") && s.ModSettings().contains("earshot_m"), "settings_changed keeps the rest");
		Check(s.ContextEnabled("equipment", true) && s.ContextEnabled("equipment", false), "character context on before any choice");
		s.Changed(json{ { "character_context", { { "player", { { "equipment", false } } }, { "npcs", { { "equipment", true } } } } } });
		Check(!s.ContextEnabled("equipment", true) && s.ContextEnabled("equipment", false), "character context per role");
		Check(s.ContextEnabled("mood", true), "an unknown key is on");
		s.Changed(json{ { "character_context", { { "player", { { "equipment", true } } }, { "npcs", { { "equipment", false } } } } } });
		Check(s.ContextEnabled("equipment", true) && !s.ContextEnabled("equipment", false), "character context replaced whole");
		s.Welcome(json::object());
		Check(!s.Tracked("combat") && s.ExternalEvents() && s.ModSettings().empty(), "a welcome starts over");
		Check(s.ContextEnabled("equipment", false), "a welcome without character_context: on again");
	}

	void LipTrackExample()
	{
		std::string error;
		const auto track = core::lip::Load((Source("tests/unit/example.ulana.ls")).string(), error);
		Check(track != nullptr, "example.ulana.ls loads: " + error);
		if (!track) return;
		Equal(track->durationMs, 1240, "duration");
		Equal(track->keys.size(), std::size_t(12), "keys");
		core::lip::Weights w;
		Check(core::lip::WeightsAt(*track, 600, w), "a face mid-line");
		Check(!core::lip::WeightsAt(*track, 5000, w), "over after its end");
		Check(core::lip::EnvelopeAt({ 0.0f, 1.0f }, 10.0, 0.05) > 0.4, "envelope interpolated");
		Check(core::lip::EnvelopeAt({ 0.0f, 1.0f }, 10.0, 1.0) < 0, "envelope over");
	}

	void WavLength()
	{
		std::string w = "RIFF\0\0\0\0WAVEfmt \x10\0\0\0"s;
		auto put32 = [&](std::uint32_t v) { for (int i = 0; i < 4; ++i) w.push_back(static_cast<char>((v >> (8 * i)) & 0xFF)); };
		w += std::string("\x01\x00\x01\x00", 4);  // PCM, mono
		put32(16000);                             // sample rate
		put32(32000);                             // byte rate
		w += std::string("\x02\x00\x10\x00", 4);  // block align, 16 bits
		w += "data";
		put32(16000);
		w += std::string(16000, '\0');
		Check(std::abs(core::WavDurationS(w) - 0.5) < 1e-9, "0.5 s wav");
		Check(core::WavDurationS("not a wav") < 0, "not a wav");
	}

	void WavPcm()
	{
		std::string w = "RIFF\0\0\0\0WAVEfmt \x10\0\0\0"s;
		auto put32 = [&](std::uint32_t v) { for (int i = 0; i < 4; ++i) w.push_back(static_cast<char>((v >> (8 * i)) & 0xFF)); };
		w += std::string("\x01\x00\x02\x00", 4);  // PCM, stereo
		put32(22050);
		put32(88200);
		w += std::string("\x04\x00\x10\x00", 4);  // block align 4, 16 bits
		w += "LIST";
		put32(4);
		w += "INFO";  // a chunk before the data is skipped
		w += "data";
		put32(8);
		w += std::string(8, '\x7F');
		const auto pcm = core::ParsePcmWav(w);
		Check(pcm.has_value(), "stereo PCM parsed");
		if (pcm) {
			Equal(pcm->channels, 2, "channels");
			Equal(pcm->sampleRate, 22050u, "rate");
			Equal(pcm->data.size(), std::size_t(8), "data");
		}
		Check(!core::ParsePcmWav("RIFF....WAVE").has_value(), "a truncated file is refused");
		std::string mp3 = w;
		mp3[20] = 0x55;  // MPEG layer 3: not PCM
		Check(!core::ParsePcmWav(mp3).has_value(), "not PCM is refused");
	}

	void SpaceFrames()
	{
		// Facing north (0): east is right, north is forward.
		auto r = core::ToFrame({ 1, 0, 0 }, 0);
		Check(std::abs(r.x - 1) < 1e-9 && std::abs(r.z) < 1e-9, "east is right when facing north");
		auto f = core::ToFrame({ 0, 1, 2 }, 0);
		Check(std::abs(f.z - 1) < 1e-9 && std::abs(f.y - 2) < 1e-9, "north is forward, z is up");
		// Facing east (pi/2): north is on the left.
		auto l = core::ToFrame({ 0, 1, 0 }, std::acos(-1.0) / 2);
		Check(std::abs(l.x + 1) < 1e-9, "north is left when facing east");
	}

	void Clock()
	{
		core::GameClock c;
		const auto t0 = core::GameClock::time_point{} + std::chrono::seconds(10);
		Check(c.Update(true, t0), "pause");
		Check(c.Now(t0 + std::chrono::seconds(5)) == c.Now(t0), "frozen while paused");
		Check(c.Update(false, t0 + std::chrono::seconds(5)), "resume");
		Check(c.Now(t0 + std::chrono::seconds(6)) == t0 + std::chrono::seconds(1), "paused span left out");
	}

	void CleanSources()
	{
		// No dates, owner names, spec ids or document paths in the source.
		const std::vector<std::string> bad = { "C-0", "C-1", "C-2", "FR-0", "Q-6", "feature 008", "RPGTox", "protocol/lipsync", "specs/",
			"Skyrim", "Papyrus", "Mantella", "2025-", "2026-" };
		for (const auto* dir : { "src", "tests", "tools" }) {
			for (const auto& f : fs::recursive_directory_iterator(Source(dir))) {
				if (!f.is_regular_file()) continue;
				const auto ext = f.path().extension().string();
				if (ext != ".cpp" && ext != ".h" && ext != ".ps1" && ext != ".py") continue;
				if (f.path().filename() == "unit_tests.cpp") continue;
				const auto text = ReadText(f.path());
				for (const auto& b : bad) Check(text.find(b) == std::string::npos, f.path().filename().string() + " contains " + b);
			}
		}
	}
}

int main(int argc, char** argv)
{
	using namespace std::literals;
	if (argc > 1 && argv[1] == "--print-mod-settings"s) {
		std::printf("%s\n", manifest::ModSettingsJson().dump(2).c_str());
		return 0;
	}
	const std::vector<std::pair<const char*, std::function<void()>>> tests = {
		{ "session ids", SessionIds },
		{ "utf-8 and names", Utf8AndNames },
		{ "keys", Keys },
		{ "manifest = profile", ManifestMatchesProfile },
		{ "settings", SettingsCoerce },
		{ "roster", RosterAndAddress },
		{ "texts", Texts },
		{ "message builders", MessagesBuild },
		{ "message parsers", MessagesParse },
		{ "world context", WorldContextBlocks },
		{ "messages = schemas", MessagesMatchSchemas },
		{ "link state", LinkState },
		{ "lip track", LipTrackExample },
		{ "wav", WavLength },
		{ "wav pcm", WavPcm },
		{ "space", SpaceFrames },
		{ "clock", Clock },
		{ "clean sources", CleanSources },
	};
	for (const auto& [name, fn] : tests) {
		g_test = name;
		const int before = g_failed;
		fn();
		std::printf("%s %s\n", g_failed == before ? "PASS" : "FAIL", name);
	}
	std::printf("%d checks, %d failed\n", g_checks, g_failed);
	return g_failed == 0 ? 0 : 1;
}
