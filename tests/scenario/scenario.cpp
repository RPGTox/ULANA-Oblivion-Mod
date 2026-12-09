// SPDX-License-Identifier: MIT
//
// Scenario test: the real link and features (features::Runtime) with a stub game, against ULANA or the fake ULANA,
// which checks every message against the protocol's schemas:
//   fake_game.exe --as-ulana --seconds 40      (another terminal), then  scenario_tests.exe
//   tools\build.ps1 -Test                      runs both
// With ULANA itself holding the ports: fake_game.exe --as-ulana --file <folder>, then scenario_tests.exe --file <folder>.
//
// The stub world: the player Champion, Lucien (target, follower) and Martin (follower). The scenario plays a load,
// the player's commands, a pause, a menu, a save, game-driven events and removals and the main menu;
// then sends every remaining message type the mod can send, so the fake ULANA checks them all. Exit code 0 when
// every expected message went out.

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <thread>

#include "core/Manifest.h"
#include "core/Messages.h"
#include "features/AutoStart.h"
#include "features/Runtime.h"

using core::json;
using namespace std::chrono_literals;

namespace
{
	constexpr game::ActorId kPlayer = 0x14;
	constexpr game::ActorId kLucien = 0x0300A2C9;
	constexpr game::ActorId kMartin = 0x0002379D;

	struct StubActor
	{
		core::Facts facts;
		core::Equipment equipment;
		core::Vec3 head;
		bool dead = false;
		bool loaded = true;
	};

	class StubGame final : public game::GameAdapter
	{
	public:
		StubGame()
		{
			auto make = [](const char* name, const char* gender, const char* id, bool player, core::Vec3 head) {
				StubActor a;
				a.facts.name = name;
				a.facts.gender = gender;
				a.facts.unique_id = id;
				a.facts.race = "Imperial";
				a.facts.voice_hint = std::string("Imperial ") + gender;
				a.facts.is_player = player;
				a.head = head;
				return a;
			};
			actors[kPlayer] = make("Champion", "male", "", true, { 0, 0, 1.7 });
			actors[kLucien] = make("Lucien", "male", "00A2C9", false, { 2, 3, 1.6 });
			actors[kMartin] = make("Martin", "male", "02379D", false, { -4, 1, 1.7 });
			actors[kLucien].facts.follower = true;
			actors[kMartin].facts.follower = true;
			actors[kLucien].equipment = { { "Leather Cuirass", "Leather Boots" }, { "Steel Longsword" }, {} };
			actors[kPlayer].equipment = { { "Elven Cuirass" }, { "Elven Bow", "Iron Arrow" }, { "Torch" } };
		}

		std::map<game::ActorId, StubActor> actors;
		game::ActorId target = kLucien;
		std::string blocker;
		bool paused = false;
		bool frozen = false;
		bool quitting = false;
		std::vector<std::string> notes;
		std::function<void(game::Command, game::ActorId)> command;
		std::vector<std::function<void(const game::WorldEvent&)>> world;
		std::vector<std::function<void(const game::VanillaLine&)>> lines;
		std::vector<std::function<void(const game::ModEvent&)>> mods;
		std::vector<std::function<void(const core::KeyChord&)>> keys;
		std::map<game::VoiceId, int> voices;  // frames left playing
		game::VoiceId nextVoice = 1;

		game::ActorId Host() override { return kPlayer; }
		bool HostReady() override { return true; }
		std::vector<game::ActorId> Followers() override { return { kLucien, kMartin }; }
		std::vector<game::ActorId> LoadedActors() override { return { kLucien, kMartin }; }
		core::Facts FactsOf(game::ActorId a) override
		{
			auto it = actors.find(a);
			if (it == actors.end()) return {};
			auto f = it->second.facts;
			if (!f.is_player) f.distance_m = DistanceM(kPlayer, a);
			return f;
		}
		core::Equipment EquipmentOf(game::ActorId a) override { return actors.contains(a) ? actors[a].equipment : core::Equipment{}; }
		game::ActorId Find(const std::string& who) override
		{
			for (const auto& [id, a] : actors) {
				if (a.facts.name == who || (!a.facts.unique_id.empty() && a.facts.unique_id == who)) return id;
			}
			return game::kNoActor;
		}
		std::string NameOf(game::ActorId a) override { return actors.contains(a) ? actors[a].facts.name : "Someone"; }
		bool IsDead(game::ActorId a) override { return !actors.contains(a) || actors[a].dead; }
		bool IsDowned(game::ActorId) override { return false; }
		bool IsLoaded(game::ActorId a) override { return actors.contains(a) && actors[a].loaded; }
		bool CanTalk(game::ActorId a) override { return actors.contains(a) && !actors[a].dead; }
		double DistanceM(game::ActorId x, game::ActorId y) override
		{
			if (!actors.contains(x) || !actors.contains(y)) return -1;
			return core::Length(actors[x].head - actors[y].head);
		}
		std::optional<core::Vec3> HeadPosition(game::ActorId a) override
		{
			if (!actors.contains(a)) return std::nullopt;
			return actors[a].head;
		}
		double Facing(game::ActorId) override { return 0.3; }
		std::optional<double> CameraHeading() override { return 0.5; }
		void ForgetActors() override {}
		std::string PlaceName() override { return place; }
		double GameHour() override { return hour; }
		std::string WeatherText() override { return weather; }
		std::string place = "Chorrol";
		double hour = 21.25;
		std::string weather = "It is snowing.";

		game::ActorId Target(bool) override { return target; }
		std::string InputBlocker() override { return blocker; }
		bool HotkeysAllowed() override { return blocker.empty(); }
		bool IsPaused() override { return paused; }
		bool IsQuitting() override { return quitting; }
		void Notify(const std::string& t) override
		{
			notes.push_back(t);
			std::printf("   in game: %s\n", t.c_str());
		}
		void ShowMessageBox(const std::string& t) override { Notify(t); }
		bool GiveEntryPoints(bool) override { return true; }
		bool CanFreeze() override { return true; }
		void Freeze(bool on) override { frozen = on; }
		bool ExclusiveFullscreen() override { return false; }

		void SubscribeKeys(std::function<void(const core::KeyChord&)> f) override { keys.push_back(std::move(f)); }
		void SubscribeCommands(std::function<void(game::Command, game::ActorId)> f) override { command = std::move(f); }
		void SubscribeWorld(std::function<void(const game::WorldEvent&)> f) override { world.push_back(std::move(f)); }
		void SubscribeVanillaLines(std::function<void(const game::VanillaLine&)> f) override { lines.push_back(std::move(f)); }
		void SubscribeModEvents(std::function<void(const game::ModEvent&)> f) override { mods.push_back(std::move(f)); }

		void PerformAction(const std::string&, game::ActorId, std::function<void(bool, const std::string&)> done) override { done(true, ""); }

		game::VoiceId PlayVoice(game::ActorId, const std::string&, std::string&) override
		{
			voices[nextVoice] = 20;
			return nextVoice++;
		}
		bool VoicePlaying(game::VoiceId v) override { return voices.contains(v) && voices[v]-- > 0; }
		void ReleaseVoice(game::VoiceId v) override { voices.erase(v); }
		bool InGameDialogue(game::ActorId) override { return false; }
		void MouthPhonemes(game::ActorId, std::shared_ptr<const core::lip::Track>, core::GameClock::time_point) override {}
		void MouthEnvelope(game::ActorId, std::vector<float>, double, core::GameClock::time_point) override {}
		void MouthStop(game::ActorId) override {}
		void KeepQuiet(const std::vector<game::ActorId>&, const std::set<game::ActorId>&) override {}

		void ShowSubtitle(const std::string& s, const std::string& t) override { std::printf("   subtitle: %s: %s\n", s.c_str(), t.c_str()); }
		void HideSubtitle() override {}

		void World(const game::WorldEvent& e)
		{
			for (auto& f : world) f(e);
		}
	};
}

int main(int argc, char** argv)
{
	std::string folder;
	int soakSeconds = 0;  // --soak N: stay in game N seconds (the reconnect test restarts ULANA meanwhile)
	for (int i = 1; i + 1 < argc; ++i) {
		if (std::strcmp(argv[i], "--file") == 0) folder = argv[i + 1];
		if (std::strcmp(argv[i], "--soak") == 0) soakSeconds = std::atoi(argv[i + 1]);
	}
	core::log::SetSink([](core::log::Level, std::string_view t) { std::printf("   log: %.*s\n", static_cast<int>(t.size()), t.data()); });

	StubGame game;
	core::GameClock clock;
	features::Runtime runtime(game, clock);
	std::map<std::string, int> sent, received;
	std::string lastAdd;  // the data of the last add_character sent
	std::vector<std::string> worldUpdates;  // the data of each world context_update (no character) sent
	features::Runtime::Config config;
	config.mod_version = "scenario";
	if (!folder.empty()) {
		config.transport = "file";
		config.folder = folder;
	}
	config.protocol_log = [&](std::string_view line) {
		std::printf("%.*s\n", static_cast<int>(std::min<std::size_t>(line.size(), 300)), line.data());
		// "<dir> <session> <type> <id> <data>"
		const std::string s(line);
		const auto a = s.find(' '), b = s.find(' ', a + 1), c = s.find(' ', b + 1);
		const std::string type = s.substr(b + 1, c - b - 1);
		(s.rfind("->", 0) == 0 ? sent : received)[type]++;
		if (s.rfind("->", 0) == 0 && type == "add_character") lastAdd = s.substr(s.find(' ', c + 1) + 1);
		if (s.rfind("->", 0) == 0 && type == "context_update" && s.find("\"character\"") == std::string::npos) {
			worldUpdates.push_back(s.substr(s.find(' ', c + 1) + 1));
		}
	};
	runtime.Install(std::move(config));

	// Data loaded: nothing may be sent before a load.
	for (int i = 0; i < 10; ++i) {
		runtime.Tick();
		std::this_thread::sleep_for(20ms);
	}
	const bool silentBeforeLoad = sent.empty();
	runtime.SessionStart();

	if (soakSeconds > 0) {
		// The reconnect test: every welcome is a (re)connection; each one gets the game's state again.
		int welcomes = 0, updates = 0;
		const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(soakSeconds);
		while (std::chrono::steady_clock::now() < end) {
			runtime.Tick();
			welcomes = received["welcome"];
			updates = sent["characters_update"];
			std::this_thread::sleep_for(20ms);
		}
		runtime.MainMenu();
		std::printf("summary: %d welcomes, %d characters_update\n", welcomes, updates);
		const bool ok = welcomes >= 2 && updates >= welcomes;
		std::printf("%s\n", ok ? "PASS reconnect": "FAIL reconnect (the mod did not connect again with its state)");
		return ok ? 0 : 1;
	}

	auto run = [&](std::chrono::milliseconds a_for, std::function<bool()> a_until = nullptr) {
		const auto end = std::chrono::steady_clock::now() + a_for;
		while (std::chrono::steady_clock::now() < end) {
			runtime.Tick();
			if (a_until && a_until()) return true;
			std::this_thread::sleep_for(20ms);
		}
		return false;
	};

	if (!run(10s, [&] { return runtime.Link().Connected(); })) {
		std::printf("FAIL scenario: ULANA (or the fake ULANA) did not answer\n");
		return 2;
	}
	// Automatic start is off by default: past its settling time, nobody is added by itself.
	run(std::chrono::duration_cast<std::chrono::milliseconds>(features::AutoStart::kSettle) + 1s);
	const bool noAutoStartWhenOff = sent["add_character"] == 0;
	// The player's commands: Add (target Lydia), then Add Followers (Faendal joins).
	game.command(game::Command::kAdd, game::kNoActor);
	run(3s, [&] { return runtime.Roster().Running(); });
	run(1500ms);  // the greeting line: subtitles, line_started / line_finished, positions
	// World context: all three blocks at the conversation's start; then only what changed (the hour, the weather).
	auto worldKeys = [](const std::string& a_data) {
		std::string keys;
		const auto d = core::json::parse(a_data, nullptr, false);
		if (d.is_object()) {
			for (const auto& b : d.value("blocks", core::json::array())) keys += (keys.empty() ? "" : ",") + b.value("key", std::string());
		}
		return keys;
	};
	bool worldOk = worldUpdates.size() == 1 && worldKeys(worldUpdates[0]) == "location,time,weather"
		&& worldUpdates[0].find("\"21:15\"") != std::string::npos && worldUpdates[0].find("It is snowing.") != std::string::npos;
	game.hour = 21.75;  // the same hour: nothing
	run(1500ms);
	worldOk = worldOk && worldUpdates.size() == 1;
	game.hour = 22.1;
	game.weather.clear();  // indoors: the weather block is removed
	run(1500ms);
	worldOk = worldOk && worldUpdates.size() == 2 && worldKeys(worldUpdates[1]) == "time,weather"
		&& worldUpdates[1].find("\"22:06\"") != std::string::npos;
	game.command(game::Command::kAddCompanions, game::kNoActor);
	run(1s);
	// A pause (game_paused), a menu (input_state), a save (game_saved).
	game.paused = true;
	game.blocker = "menu";
	run(500ms);
	game.paused = false;
	game.blocker.clear();
	run(500ms);
	runtime.Saved("Save 3 - Champion");
	// Remove a non-participant: nothing is sent.
	const int removesBefore = sent["remove_character"];
	game.actors[0xBEEF] = game.actors[kMartin];
	game.actors[0xBEEF].facts.name = "Stranger";
	game.actors[0xBEEF].facts.unique_id = "00BEEF";
	game.target = 0xBEEF;
	game.command(game::Command::kRemove, game::kNoActor);
	run(300ms);
	const bool removeOfOutsiderSilent = sent["remove_character"] == removesBefore;
	// Remove a participant (the player's command): no reason.
	game.target = kMartin;
	game.command(game::Command::kRemove, game::kNoActor);
	run(1s);
	// The world: a fight starts, Lucien is hurt, the player walks into a town, then Lucien dies (removed by the
	// game with a roleplay reason).
	game.World({ game::WorldEvent::Kind::kCombatStart, kLucien, 0x99, "Lucien", "Bandit", "" });
	game.World({ game::WorldEvent::Kind::kHit, kLucien, 0x99, "Lucien", "Bandit", "Iron Mace" });  // told without the weapon
	// Another mod's event; the player kills the bandit.
	for (auto& f : game.mods) f({ "RoleplayEventNeedingReaction", "The bells of Chorrol ring out.", "Bells.esp" });
	game.World({ game::WorldEvent::Kind::kDeath, 0x99, kPlayer, "Bandit", "Champion", "Iron Longsword" });
	game.World({ game::WorldEvent::Kind::kLocation, kPlayer, game::kNoActor, "Champion", "", "Chorrol" });
	run(500ms);
	game.World({ game::WorldEvent::Kind::kDeath, kLucien, game::kNoActor, "Lucien", "", "" });
	game.actors[kLucien].dead = true;
	run(1s);
	game.actors[kLucien].dead = false;
	// A new conversation, ended by the player.
	game.target = kMartin;
	game.command(game::Command::kAdd, game::kNoActor);
	run(2s);
	game.command(game::Command::kEnd, game::kNoActor);
	run(1s);
	// Automatic start on: a new load starts a conversation with the followers by itself, without a reason.
	runtime.Settings().Assign(core::json{ { core::manifest::id::kAutoStartCompanions, true } });
	const int addsBefore = sent["add_character"];
	runtime.SessionStart();
	run(std::chrono::duration_cast<std::chrono::milliseconds>(features::AutoStart::kSettle) + 3s,
		[&] { return sent["add_character"] > addsBefore; });
	run(1s);
	bool autoStartOk = sent["add_character"] == addsBefore + 1;
	if (autoStartOk) {
		const auto data = core::json::parse(lastAdd, nullptr, false);
		autoStartOk = data.is_object() && !data.contains("reason") && data.value("characters", core::json::array()).size() == 2;
	}
	// Once per load: nothing more after the conversation ends.
	game.command(game::Command::kEnd, game::kNoActor);
	run(std::chrono::duration_cast<std::chrono::milliseconds>(features::AutoStart::kSettle) + 1s);
	autoStartOk = autoStartOk && sent["add_character"] == addsBefore + 1;
	runtime.Settings().Assign(core::json::object());

	// Every other message the mod can send, through the same builders and link, for the schema check.
	auto& link = runtime.Link();
	core::Facts lucien = game.FactsOf(kLucien);
	// The fake ULANA tracks no event kinds (the Events feature then stays quiet): each declared kind once here.
	for (const auto& e : core::manifest::EventKinds()) link.Request("game_event", core::msg::GameEvent("Lucien is hurt.", e.kind));
	link.Request("game_event", core::msg::ExternalGameEvent("A bell tolls.", "RoleplayEvent", "", false));
	link.Request("vanilla_line", core::msg::VanillaLine("Lucien", "What do you want?", "Champion"));
	link.Request("interrupt_speech", core::msg::InterruptSpeech(""));
	link.Request("display_mode", core::msg::DisplayMode(true));
	link.Fact("characters_update", core::msg::CharactersUpdate({ game.FactsOf(kPlayer), lucien }));
	run(1500ms);

	// The main menu: goodbye_ULANA.
	runtime.MainMenu();
	run(300ms);

	const std::set<std::string> expected = { "hello_ULANA", "characters_update", "add_character", "remove_character",
		"end_conversation", "game_session", "game_saved", "game_paused", "input_state", "positions", "game_event",
		"line_started", "line_finished", "display_mode", "vanilla_line", "interrupt_speech", "context_update", "goodbye_ULANA" };
	bool ok = silentBeforeLoad && removeOfOutsiderSilent && noAutoStartWhenOff && autoStartOk && worldOk;
	if (!worldOk) {
		std::printf("FAIL world context: expected location,time,weather at the start, then time,weather (sent %zu)\n", worldUpdates.size());
		for (const auto& w : worldUpdates) std::printf("  %s\n", w.c_str());
	}
	if (!noAutoStartWhenOff) std::printf("FAIL a conversation started by itself with the automatic start off\n");
	if (!autoStartOk) std::printf("FAIL automatic start: expected one add_character of both followers, no reason (last: %s)\n", lastAdd.c_str());
	if (!silentBeforeLoad) std::printf("FAIL something was sent before the load\n");
	if (!removeOfOutsiderSilent) std::printf("FAIL Remove on a non-participant sent a request\n");
	for (const auto& t : expected) {
		if (!sent.contains(t) && t != "game_session") {
			std::printf("FAIL never sent: %s\n", t.c_str());
			ok = false;
		}
	}
	for (const auto& t : { "welcome", "conversation_started", "npc_line", "result" }) {
		if (!received.contains(t)) {
			std::printf("FAIL never received: %s\n", t);
			ok = false;
		}
	}
	std::printf("summary: sent");
	for (const auto& [t, n] : sent) std::printf(" %s=%d", t.c_str(), n);
	std::printf("\n%s\n", ok ? "PASS scenario" : "FAIL scenario");
	return ok ? 0 : 1;
}
