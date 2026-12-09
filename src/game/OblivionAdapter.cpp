// SPDX-License-Identifier: MIT
#include "game/OblivionAdapter.h"

#include <algorithm>
#include <cmath>
#include <format>

#include "core/Address.h"
#include "core/Log.h"
#include "game/Engine.h"
#include "game/Combat.h"
#include "game/Dialogue.h"
#include "game/Face.h"
#include "game/Hooks.h"
#include "game/ModEvents.h"
#include "game/Powers.h"
#include "game/UlanaForms.h"
#include "game/Voices.h"
#include "obse/GameObjects.h"

namespace game
{
	namespace
	{
		// DirectInput scan codes of the modifiers.
		constexpr std::uint32_t kLShift = 0x2A, kRShift = 0x36, kLCtrl = 0x1D, kRCtrl = 0x9D, kLAlt = 0x38, kRAlt = 0xB8;

		bool IsModifier(std::uint32_t a_code)
		{
			return a_code == kLShift || a_code == kRShift || a_code == kLCtrl || a_code == kRCtrl || a_code == kLAlt ||
			       a_code == kRAlt;
		}

		Actor* Of(ActorId a_id) { return Engine::ActorById(a_id); }

		std::string Shown(Actor* a_actor) { return core::SanitizeName(Engine::Name(a_actor)); }

		// "offended" lowers the disposition toward the player by this much, never closer than kAggressionMargin to
		// the character's aggression (below it, a character attacks on sight).
		constexpr int kOffence = 15;
		constexpr int kAggressionMargin = 10;
		constexpr auto kPackageWait = std::chrono::seconds(3);

		std::uint32_t FollowPackageId() { return Engine::UlanaFormId(forms::kFollowPackage); }
	}

	void OblivionAdapter::Install()
	{
		if (!Face::Install()) core::log::Warn("lip sync unavailable: voices play without mouth movement");
		Combat::Install();
		Dialogue::Install();
	}

	void OblivionAdapter::SessionReset()
	{
		_watcher.Reset();
		Powers::Reset();
		ModEvents::Clear();
		Dialogue::Clear();
		_offended.clear();
		for (auto& w : _packageWaits) w.done(false, "a game was loaded");
		_packageWaits.clear();
		_down.clear();
	}

	void OblivionAdapter::Silence()
	{
		Face::StopAll();
		Voices::StopAll();
	}

	void OblivionAdapter::Tick()
	{
		const auto now = _clock.Now();
		PollKeys();
		if (HostReady()) {
			Powers::Poll([this](Command a_command) {
				for (auto& fn : _commands) fn(a_command, kNoActor);
			});
			_watcher.Tick(now, [this](const WorldEvent& a_e) {
				for (auto& fn : _world) fn(a_e);
			});
			for (const auto& e : ModEvents::Drain()) {
				for (auto& fn : _modEvents) fn(e);
			}
			CheckPackageWaits();
			ReadTopicClicks();
			for (const auto& l : Dialogue::Drain()) {
				VanillaLine v{ l.speaker, l.text, l.listener, l.choice };
				for (auto& fn : _lines) fn(v);
			}
		}
		// Voices hold with the game; their placement follows the speakers' heads.
		const bool paused = IsPaused();
		if (paused != _paused) {
			_paused = paused;
			Voices::Hold(paused);
		}
		if (auto player = Engine::Player()) {
			const auto head = Engine::HeadPosition(player).value_or(Engine::Position(player));
			const double heading = CameraHeading().value_or(Engine::Heading(player));
			const float master = Engine::IniFloat("fDefaultMasterVolume:Audio").value_or(1.0f);
			const float voice = Engine::IniFloat("fDefaultVoiceVolume:Audio").value_or(1.0f);
			Voices::Update(head, heading, [](std::uint32_t a_id) { return Engine::HeadPosition(Engine::ActorById(a_id)); },
				master * voice);
		}
		Face::Tick(now);
	}

	// Keys are read from xOBSE's view of the keyboard (DirectInput) and from Windows' key state, only while the game
	// has the focus (the frame hook runs only then). Windows' state is there for setups where another DirectInput
	// wrapper keeps xOBSE from seeing the keys. A chord is the main key going down with the modifiers held then.
	void OblivionAdapter::PollKeys()
	{
		std::set<std::uint32_t> down;
		for (std::uint32_t code = 1; code < 256; ++code) {
			const bool obse = Engine::KeyDown(code);
			const bool windows = Engine::WindowsKeyDown(code);
			if (!obse && !windows) continue;
			down.insert(code);
			if (windows && !obse && !_down.contains(code) && !IsModifier(code) && !_toldObseBlind) {
				_toldObseBlind = true;
				core::log::Info("keys: xOBSE did not see key 0x{:02X} that Windows reports held (another DirectInput "
				                "wrapper, such as a dinput8.dll in the game folder?): Windows' key state is read too",
					code);
			}
		}
		for (auto code : down) {
			if (_down.contains(code) || IsModifier(code)) continue;
			core::KeyChord chord;
			chord.code = code;
			chord.shift = down.contains(kLShift) || down.contains(kRShift);
			chord.ctrl = down.contains(kLCtrl) || down.contains(kRCtrl);
			chord.alt = down.contains(kLAlt);
			chord.altGr = down.contains(kRAlt);
			// AltGr reaches Windows as right Alt plus a left Ctrl it adds itself: that Ctrl is not the player's.
			if (chord.altGr && down.contains(kLCtrl) && !down.contains(kRCtrl)) chord.ctrl = false;
			for (auto& fn : _keys) fn(chord);
		}
		_down.swap(down);
	}

	// ---- characters ----

	ActorId OblivionAdapter::Host() { return Engine::IdOf(Engine::Player()); }

	bool OblivionAdapter::HostReady()
	{
		auto p = Engine::Player();
		return p && p->niNode && p->parentCell && !Engine::MainMenuOpen() && !Engine::LoadingOpen();
	}

	std::vector<ActorId> OblivionAdapter::Followers()
	{
		std::vector<ActorId> out;
		for (auto a : Engine::Followers()) {
			if (Engine::Loaded(a) && !Engine::Dead(a)) out.push_back(Engine::IdOf(a));
		}
		return out;
	}

	std::vector<ActorId> OblivionAdapter::LoadedActors()
	{
		std::vector<ActorId> out;
		for (auto a : Engine::HighActors()) {
			if (Engine::Loaded(a)) out.push_back(Engine::IdOf(a));
		}
		return out;
	}

	core::Facts OblivionAdapter::FactsOf(ActorId a_id)
	{
		core::Facts f;
		Actor* a = Of(a_id);
		if (!a) return f;
		auto player = Engine::Player();
		f.is_player = a == player;
		f.name = Shown(a);
		if (f.name.empty()) return f;
		f.gender = Engine::Creature(a) ? "other" : (Engine::Female(a) ? "female" : "male");
		f.race = Engine::Race(a);
		if (const auto voice = Engine::VoiceRace(a); !voice.empty()) {
			// Oblivion's voices are chosen by race and sex: "Imperial male".
			f.voice_hint = voice + (Engine::Female(a) ? " female" : " male");
		}
		if (f.is_player) return f;  // no unique id for the player: the profile matches the player by name
		f.unique_id = core::LocalFormId(a_id);
		if (const auto base = Engine::BaseId(a); base && (base >> 24) != 0xFF) f.template_id = core::LocalFormId(base);
		f.follower = Engine::Follower(a);
		f.distance_m = DistanceM(Host(), a_id);
		_known[f.name] = a_id;
		_known[f.unique_id] = a_id;
		return f;
	}

	core::Equipment OblivionAdapter::EquipmentOf(ActorId a_id) { return Engine::Equipped(Of(a_id)); }

	std::string OblivionAdapter::PlaceName() { return Engine::PlaceName(); }
	double OblivionAdapter::GameHour() { return Engine::GameHour(); }
	std::string OblivionAdapter::WeatherText() { return Engine::WeatherText(); }

	ActorId OblivionAdapter::Find(const std::string& a_who)
	{
		if (a_who.empty()) return kNoActor;
		if (auto it = _known.find(a_who); it != _known.end() && Of(it->second)) return it->second;
		auto matches = [&](Actor* a) {
			const ActorId id = Engine::IdOf(a);
			return core::LocalFormId(id) == a_who || Shown(a) == a_who;
		};
		if (auto p = Engine::Player(); p && Shown(p) == a_who) return Engine::IdOf(p);
		for (auto a : Engine::Followers()) {
			if (matches(a)) return Engine::IdOf(a);
		}
		for (auto a : Engine::HighActors()) {
			if (matches(a)) return Engine::IdOf(a);
		}
		return kNoActor;
	}

	std::string OblivionAdapter::NameOf(ActorId a_id)
	{
		const std::string n = Shown(Of(a_id));
		return n.empty() ? "Someone" : n;
	}

	bool OblivionAdapter::IsDead(ActorId a_id) { return Engine::Dead(Of(a_id)); }

	// Oblivion has no bleed-out: an essential character falls unconscious and gets up again, staying in the
	// conversation.
	bool OblivionAdapter::IsDowned(ActorId) { return false; }

	bool OblivionAdapter::IsLoaded(ActorId a_id) { return Engine::Loaded(Of(a_id)); }

	bool OblivionAdapter::CanTalk(ActorId a_id)
	{
		Actor* a = Of(a_id);
		return a && a != Engine::Player() && Engine::Loaded(a) && !Engine::Dead(a) && !Shown(a).empty();
	}

	double OblivionAdapter::DistanceM(ActorId a_a, ActorId a_b)
	{
		Actor* a = Of(a_a);
		Actor* b = Of(a_b);
		if (!a || !b) return -1.0;
		if (!Engine::SameSpace(a, b)) return 1.0e9;  // another cell or worldspace: out of any reach
		return core::Length(Engine::Position(a) - Engine::Position(b));
	}

	std::optional<core::Vec3> OblivionAdapter::HeadPosition(ActorId a_id) { return Engine::HeadPosition(Of(a_id)); }

	double OblivionAdapter::Facing(ActorId a_id) { return Engine::Heading(Of(a_id)); }

	// The camera looks along the line from itself to the player's head; in first person (the camera in the head)
	// there is no such line and the player's facing is used.
	std::optional<double> OblivionAdapter::CameraHeading()
	{
		auto player = Engine::Player();
		const auto cam = Engine::CameraPosition();
		const auto head = Engine::HeadPosition(player);
		if (!cam || !head) return std::nullopt;
		const double dx = head->x - cam->x, dy = head->y - cam->y;
		if (std::sqrt(dx * dx + dy * dy) < 0.3) return std::nullopt;
		return std::atan2(dx, dy);
	}

	// ---- player input and UI ----

	ActorId OblivionAdapter::Target(bool a_dialogueFirst)
	{
		if (a_dialogueFirst) {
			if (Actor* s = Engine::DialogueSpeaker(); s && !Engine::Dead(s)) return Engine::IdOf(s);
		}
		Actor* t = Engine::CrosshairActor();
		return t && t != Engine::Player() ? Engine::IdOf(t) : kNoActor;
	}

	std::string OblivionAdapter::InputBlocker()
	{
		if (Engine::MainMenuOpen()) return "main menu";
		if (Engine::LoadingOpen()) return "loading";
		if (Engine::ConsoleOpen()) return "text input";
		if (Engine::DialogueOpen()) return "vanilla dialogue";
		if (Hooks::MenuMode()) return "menu";  // the engine's own menus; ULANA's pause is not a blocker
		if (auto p = Engine::Player(); p && Engine::Dead(p)) return "death screen";
		return {};
	}

	bool OblivionAdapter::HotkeysAllowed() { return InputBlocker().empty(); }

	bool OblivionAdapter::IsPaused() { return Hooks::MenuMode() || Hooks::Frozen(); }

	bool OblivionAdapter::IsQuitting() { return Engine::Quitting(); }

	void OblivionAdapter::Notify(const std::string& a_text) { Engine::Notify(a_text); }

	void OblivionAdapter::ShowMessageBox(const std::string& a_text) { Engine::MessageBox(a_text); }

	bool OblivionAdapter::GiveEntryPoints(bool a_powers)
	{
		if (!HostReady()) return false;
		return Powers::Give(a_powers);
	}

	bool OblivionAdapter::CanFreeze() { return Hooks::CanFreeze(); }

	void OblivionAdapter::Freeze(bool a_on) { Hooks::SetFrozen(a_on); }

	bool OblivionAdapter::ExclusiveFullscreen() { return Engine::IniBool("bFull Screen:Display").value_or(false); }

	// ---- speech ----

	VoiceId OblivionAdapter::PlayVoice(ActorId a_speaker, const std::string& a_clipUtf8, std::string& a_why)
	{
		return Voices::Play(a_speaker, a_clipUtf8, a_why);
	}

	bool OblivionAdapter::VoicePlaying(VoiceId a_voice) { return Voices::Playing(a_voice); }

	void OblivionAdapter::ReleaseVoice(VoiceId a_voice) { Voices::Release(a_voice); }

	bool OblivionAdapter::InGameDialogue(ActorId a_actor)
	{
		Actor* s = Engine::DialogueSpeaker();
		return s && Engine::IdOf(s) == a_actor;
	}

	void OblivionAdapter::MouthPhonemes(ActorId a_actor, std::shared_ptr<const core::lip::Track> a_track, core::GameClock::time_point a_start)
	{
		Face::Phonemes(a_actor, std::move(a_track), a_start);
	}

	void OblivionAdapter::MouthEnvelope(ActorId a_actor, std::vector<float> a_values, double a_rateHz, core::GameClock::time_point a_start)
	{
		Face::Envelope(a_actor, std::move(a_values), a_rateHz, a_start);
	}

	void OblivionAdapter::MouthStop(ActorId a_actor) { Face::Stop(a_actor); }

	// Oblivion's own chatter cannot be silenced per character from a plugin: nothing is done.
	void OblivionAdapter::KeepQuiet(const std::vector<ActorId>&, const std::set<ActorId>&) {}

	void OblivionAdapter::SetListening(bool a_on) { ModEvents::SetListening(a_on); }

	void OblivionAdapter::ShowSubtitle(const std::string& a_speaker, const std::string& a_text) { Dialogue::ShowSubtitle(a_speaker, a_text); }

	void OblivionAdapter::HideSubtitle() { Dialogue::HideSubtitle(); }

	void OblivionAdapter::ReadTopicClicks()
	{
		if (_talkTopic.empty()) {
			_talkTopic = Engine::FormNameById(Engine::UlanaFormId(forms::kTalkTopic));
			_leaveTopic = Engine::FormNameById(Engine::UlanaFormId(forms::kLeaveTopic));
			if (_talkTopic.empty()) return;  // ULANA.esp not active
			Dialogue::SetOwnTopics({ _talkTopic, _leaveTopic });
		}
		for (const auto& c : Dialogue::DrainClicks()) {
			const Command command = c.text == _leaveTopic ? Command::kRemove : Command::kAdd;
			core::log::Info("dialogue topic \"{}\" with {}", c.text, Shown(Of(c.speaker)));
			for (auto& fn : _commands) fn(command, c.speaker);
		}
	}

	void OblivionAdapter::CheckPackageWaits()
	{
		const std::uint32_t ours = FollowPackageId();
		const auto now = _clock.Now();
		std::erase_if(_packageWaits, [&](PackageWait& w) {
			Actor* actor = Of(w.actor);
			const std::uint32_t current = actor ? Engine::CurrentPackageId(actor) : 0;
			if (actor && (current == ours) == w.following) {
				core::log::Info("{} {} following", Shown(actor), w.following ? "is now" : "is no longer");
				w.done(true, "");
				return true;
			}
			if (!actor || now >= w.until) {
				w.done(false, std::format("the character's package stayed {:08X}", current));
				return true;
			}
			return false;
		});
	}

	// Every action runs through the game's own script commands on the character.
	void OblivionAdapter::PerformAction(const std::string& a_action, ActorId a_actor,
		std::function<void(bool, const std::string&)> a_done)
	{
		Actor* actor = Of(a_actor);
		auto player = Engine::Player();
		if (!actor || !player) return a_done(false, "the character or the player is not loaded");
		if (a_action == "follow" || a_action == "stop_following") {
			const std::uint32_t ours = FollowPackageId();
			if (ours == 0) return a_done(false, "ULANA.esp is not active (no follow package)");
			const std::uint32_t before = Engine::CurrentPackageId(actor);
			const bool follow = a_action == "follow";
			core::log::Info("action {} on {}: current package {:08X}", a_action, Shown(actor), before);
			if (follow && before == ours) return a_done(true, "");
			// Only ULANA's own follow package is taken away, never one a quest gave.
			if (!follow && before != ours) return a_done(false, std::format("not following through ULANA (package {:08X})", before));
			// Forms by hex id, like the lesser powers' lines (proven in game), not by editor id.
			const std::string line = follow ? std::format("AddScriptPackage {:08X}", ours) : std::string("RemoveScriptPackage");
			// The lines' results say little (see Engine::RunConsole): the package is checked instead.
			const bool ran = Engine::RunOn(actor, line);
			Engine::RunOn(actor, "EvaluatePackage");
			core::log::Debug("action {}: \"{}\" answered {}", a_action, line, ran);
			_packageWaits.push_back({ a_actor, follow, _clock.Now() + kPackageWait, std::move(a_done) });
			CheckPackageWaits();
			return;
		}
		if (a_action == "offended" || a_action == "forgiven") {
			if (Engine::Creature(actor)) return a_done(false, "a creature has no disposition");
			const auto disposition = Engine::Disposition(actor, player);
			if (!disposition) return a_done(false, "no disposition");
			int change = 0;
			if (a_action == "offended") {
				const int floor = static_cast<int>(std::ceil(Engine::Aggression(actor))) + kAggressionMargin;
				change = -std::min(kOffence, std::max(0, *disposition - floor));
				_offended[a_actor] -= change;
			} else {
				auto it = _offended.find(a_actor);
				if (it == _offended.end()) return a_done(false, "not offended in this game session");
				change = it->second;
				_offended.erase(it);
			}
			if (change != 0) {
				Engine::RunOn(actor, std::format("ModDisposition player {}", change));
				const auto after = Engine::Disposition(actor, player);
				if (!after || *after == *disposition) {
					// Not changed after all: what is owed stays as it was.
					if (a_action == "offended") {
						_offended[a_actor] += change;
					} else {
						_offended[a_actor] = change;
					}
					return a_done(false, "ModDisposition did not change the disposition");
				}
				core::log::Info("{} {}: disposition {} -> {}", a_action, Shown(actor), *disposition, *after);
			}
			return a_done(true, "");
		}
		a_done(false, "unknown action");
	}
}
