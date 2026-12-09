#pragma once
// SPDX-License-Identifier: MIT
//
// The game port: the only way the generic features reach the game. No game type crosses it: an actor is an
// opaque id, positions are metres. The Oblivion implementation is game/OblivionAdapter; the scenario tests use a
// stub. Every call happens on the game's main thread, and every subscriber is called there too.

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "core/Clock.h"
#include "core/Facts.h"
#include "core/Keys.h"
#include "core/LipTrack.h"
#include "core/Space.h"
#include "core/WorldContext.h"

namespace game
{
	using ActorId = std::uint32_t;
	constexpr ActorId kNoActor = 0;

	// The player's commands, from a key or a lesser power.
	enum class Command : int
	{
		kAdd = 1,
		kRemove = 2,
		kEnd = 3,
		kAddCompanions = 4,
	};

	// Something that happened in the world, already on the main thread. Names are the ones the player sees.
	struct WorldEvent
	{
		enum class Kind
		{
			kDeath,        // actor died; other = the killer when known (or nobody), what = the weapon when known
			kHit,          // actor lost health in a fight; other = the attacker when known (or nobody); no weapon
			kCombatStart,  // actor starts fighting; other = its target (or nobody)
			kCombatEnd,    // actor stops fighting
			kLocation,     // actor (the player) arrives at `what`
			kFastTravel,   // a loading screen moved the player (fast travel, a door to another area)
		};
		Kind kind;
		ActorId actor = kNoActor;
		ActorId other = kNoActor;
		std::string actor_name;
		std::string other_name;
		std::string what;
	};

	// A line said in the game's own dialogue (dialogue menu, greetings, conversations), not ULANA's.
	struct VanillaLine
	{
		ActorId speaker = kNoActor;
		std::string text;
		ActorId listener = kNoActor;  // the player when the speaker answers in the dialogue menu
		std::string choice;           // the player's dialogue choice this line answers ("" = none, or already told)
	};

	// An event another mod sent (through ULANA.esp's events quest, or xOBSE plugin messaging).
	struct ModEvent
	{
		std::string name;    // the API event name
		std::string text;
		std::string source;  // the sending mod ("" = unknown)
	};

	using VoiceId = std::uint64_t;  // 0 = none

	class GameAdapter
	{
	public:
		virtual ~GameAdapter() = default;

		// ---- characters ----
		virtual ActorId Host() = 0;                     // the player character (kNoActor before a game is loaded)
		virtual bool HostReady() = 0;                   // in a loaded game, the player's 3D loaded
		virtual std::vector<ActorId> Followers() = 0;   // loaded, alive
		virtual std::vector<ActorId> LoadedActors() = 0;
		virtual core::Facts FactsOf(ActorId a_actor) = 0;  // name "" = cannot take part
		virtual core::Equipment EquipmentOf(ActorId a_actor) = 0;  // what it has equipped now (empty for creatures)
		virtual ActorId Find(const std::string& a_who) = 0;  // a unique id or a name
		virtual std::string NameOf(ActorId a_actor) = 0;     // the name the player sees ("Someone" when unnamed)
		virtual bool IsDead(ActorId a_actor) = 0;
		virtual bool IsDowned(ActorId a_actor) = 0;
		virtual bool IsLoaded(ActorId a_actor) = 0;
		virtual bool CanTalk(ActorId a_actor) = 0;
		virtual double DistanceM(ActorId a_a, ActorId a_b) = 0;  // < 0 when unknown
		virtual std::optional<core::Vec3> HeadPosition(ActorId a_actor) = 0;  // world, metres
		virtual double Facing(ActorId a_actor) = 0;                           // heading, radians
		virtual std::optional<double> CameraHeading() = 0;
		virtual void ForgetActors() = 0;  // a new session: cached actors are dropped

		// ---- world ----
		// Asked only while HostReady, and only for a world context key that is on.
		virtual std::string PlaceName() = 0;    // the name players know ("" = unknown: ULANA's default location)
		virtual double GameHour() = 0;          // the game's clock, [0, 24) (< 0 = unknown)
		virtual std::string WeatherText() = 0;  // one sentence ("" = none, e.g. indoors)

		// ---- player input and UI ----
		virtual ActorId Target(bool a_dialogueFirst) = 0;
		virtual std::string InputBlocker() = 0;  // "" = input allowed; else menu / dialogue / cutscene / ...
		virtual bool HotkeysAllowed() = 0;
		virtual bool IsPaused() = 0;
		virtual bool IsQuitting() = 0;
		virtual void Notify(const std::string& a_text) = 0;
		virtual void ShowMessageBox(const std::string& a_text) = 0;
		// Gives or takes the player's lesser powers. False: the player is not ready yet.
		virtual bool GiveEntryPoints(bool a_powers) = 0;
		// ULANA's pause can be done in this game (its engine patch is in place).
		virtual bool CanFreeze() = 0;
		// ULANA's pause: the game's time stops as in a menu that pauses it (IsPaused() true), while the input
		// checks above still see no menu.
		virtual void Freeze(bool a_on) = 0;
		virtual bool ExclusiveFullscreen() = 0;

		// ---- subscriptions ----
		virtual void SubscribeKeys(std::function<void(const core::KeyChord&)> a_fn) = 0;
		virtual void SubscribeCommands(std::function<void(Command, ActorId)> a_fn) = 0;
		virtual void SubscribeWorld(std::function<void(const WorldEvent&)> a_fn) = 0;
		virtual void SubscribeVanillaLines(std::function<void(const VanillaLine&)> a_fn) = 0;
		virtual void SubscribeModEvents(std::function<void(const ModEvent&)> a_fn) = 0;

		// ---- actions ----
		// Performs a declared action; a_done(success, technical detail for the log), maybe later.
		virtual void PerformAction(const std::string& a_action, ActorId a_actor,
			std::function<void(bool, const std::string&)> a_done) = 0;

		// ---- speech ----
		// Plays a clip from the speaker. 0 when it cannot (a_why says why).
		virtual VoiceId PlayVoice(ActorId a_speaker, const std::string& a_clipUtf8, std::string& a_why) = 0;
		virtual bool VoicePlaying(VoiceId a_voice) = 0;
		virtual void ReleaseVoice(VoiceId a_voice) = 0;
		// The speaker is in the game's own dialogue with the player: it comes first.
		virtual bool InGameDialogue(ActorId a_actor) = 0;
		// The speaker's face, from a_start (game clock).
		virtual void MouthPhonemes(ActorId a_actor, std::shared_ptr<const core::lip::Track> a_track, core::GameClock::time_point a_start) = 0;
		virtual void MouthEnvelope(ActorId a_actor, std::vector<float> a_values, double a_rateHz, core::GameClock::time_point a_start) = 0;
		virtual void MouthStop(ActorId a_actor) = 0;
		// Per frame during speech: the participants and the characters saying a ULANA line (the game may quiet
		// their own chatter).
		virtual void KeepQuiet(const std::vector<ActorId>& a_participants, const std::set<ActorId>& a_sayingUlanaLine) = 0;

		// ---- subtitles ----
		virtual void ShowSubtitle(const std::string& a_speaker, const std::string& a_text) = 0;
		virtual void HideSubtitle() = 0;
	};
}
