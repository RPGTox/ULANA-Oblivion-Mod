#pragma once
// SPDX-License-Identifier: MIT
//
// GameAdapter for Oblivion 1.2.0.416 with xOBSE. An actor id is its reference's form id. Main thread.

#include <chrono>
#include <set>
#include <unordered_map>

#include "game/GameAdapter.h"
#include "game/World.h"

namespace game
{
	class OblivionAdapter final : public GameAdapter
	{
	public:
		explicit OblivionAdapter(const core::GameClock& a_clock) : _clock(a_clock) {}

		// Once xOBSE's plugins are loaded: the face hook.
		void Install();
		// Per frame, after the features: keys, powers, the world, the voices and the faces.
		void Tick();
		// A new session (a load): the world's baseline, the powers' effects.
		void SessionReset();
		// The main menu, the game closing: every voice and face stops.
		void Silence();

		ActorId Host() override;
		bool HostReady() override;
		std::vector<ActorId> Followers() override;
		std::vector<ActorId> LoadedActors() override;
		core::Facts FactsOf(ActorId a_actor) override;
		core::Equipment EquipmentOf(ActorId a_actor) override;
		std::string PlaceName() override;
		double GameHour() override;
		std::string WeatherText() override;
		ActorId Find(const std::string& a_who) override;
		std::string NameOf(ActorId a_actor) override;
		bool IsDead(ActorId a_actor) override;
		bool IsDowned(ActorId a_actor) override;
		bool IsLoaded(ActorId a_actor) override;
		bool CanTalk(ActorId a_actor) override;
		double DistanceM(ActorId a_a, ActorId a_b) override;
		std::optional<core::Vec3> HeadPosition(ActorId a_actor) override;
		double Facing(ActorId a_actor) override;
		std::optional<double> CameraHeading() override;
		void ForgetActors() override { _known.clear(); }

		ActorId Target(bool a_dialogueFirst) override;
		std::string InputBlocker() override;
		bool HotkeysAllowed() override;
		bool IsPaused() override;
		bool IsQuitting() override;
		void Notify(const std::string& a_text) override;
		void ShowMessageBox(const std::string& a_text) override;
		bool GiveEntryPoints(bool a_powers) override;
		bool CanFreeze() override;
		void Freeze(bool a_on) override;
		bool ExclusiveFullscreen() override;

		void SubscribeKeys(std::function<void(const core::KeyChord&)> a_fn) override { _keys.push_back(std::move(a_fn)); }
		void SubscribeCommands(std::function<void(Command, ActorId)> a_fn) override { _commands.push_back(std::move(a_fn)); }
		void SubscribeWorld(std::function<void(const WorldEvent&)> a_fn) override { _world.push_back(std::move(a_fn)); }
		void SubscribeVanillaLines(std::function<void(const VanillaLine&)> a_fn) override { _lines.push_back(std::move(a_fn)); }
		void SubscribeModEvents(std::function<void(const ModEvent&)> a_fn) override { _modEvents.push_back(std::move(a_fn)); }

		void PerformAction(const std::string& a_action, ActorId a_actor,
			std::function<void(bool, const std::string&)> a_done) override;

		VoiceId PlayVoice(ActorId a_speaker, const std::string& a_clipUtf8, std::string& a_why) override;
		bool VoicePlaying(VoiceId a_voice) override;
		void ReleaseVoice(VoiceId a_voice) override;
		bool InGameDialogue(ActorId a_actor) override;
		void MouthPhonemes(ActorId a_actor, std::shared_ptr<const core::lip::Track> a_track, core::GameClock::time_point a_start) override;
		void MouthEnvelope(ActorId a_actor, std::vector<float> a_values, double a_rateHz, core::GameClock::time_point a_start) override;
		void MouthStop(ActorId a_actor) override;
		void KeepQuiet(const std::vector<ActorId>& a_participants, const std::set<ActorId>& a_sayingUlanaLine) override;

		void ShowSubtitle(const std::string& a_speaker, const std::string& a_text) override;
		void HideSubtitle() override;

		// ULANAEvents.Listening for script mods: ULANA is connected and a conversation runs.
		void SetListening(bool a_on);

	private:
		void PollKeys();

		const core::GameClock& _clock;
		std::unordered_map<std::string, ActorId> _known;  // address -> actor
		std::set<std::uint32_t> _down;                    // keys held at the last frame
		bool _toldObseBlind = false;                      // logged once: xOBSE missed a key Windows saw
		bool _paused = false;
		std::vector<std::function<void(const core::KeyChord&)>> _keys;
		std::vector<std::function<void(Command, ActorId)>> _commands;
		std::vector<std::function<void(const WorldEvent&)>> _world;
		std::vector<std::function<void(const VanillaLine&)>> _lines;
		std::vector<std::function<void(const ModEvent&)>> _modEvents;
		std::unordered_map<ActorId, int> _offended;
		// Follow / stop following: done once the character's current package is (or no longer is) ULANA's.
		struct PackageWait
		{
			ActorId actor = kNoActor;
			bool following = true;  // the state awaited
			core::GameClock::time_point until{};  // game time: the AI stands still while the game is paused
			std::function<void(bool, const std::string&)> done;
		};
		std::vector<PackageWait> _packageWaits;
		void CheckPackageWaits();
		// ULANA.esp's dialogue topics as shown ("" until read from the loaded game data).
		std::string _talkTopic, _leaveTopic;
		void ReadTopicClicks();  // disposition taken by "offended", given back by "forgiven"
		World _watcher;
	};
}
