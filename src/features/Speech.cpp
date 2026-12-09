// SPDX-License-Identifier: MIT
#include "features/Speech.h"

#include <algorithm>
#include <filesystem>

#include "core/Manifest.h"
#include "core/Wav.h"

namespace features
{
	using core::json;
	using namespace std::chrono_literals;

	namespace
	{
		constexpr double kSoundWaitS = 0.5;      // a sound not playing after this: the line is not heard
		constexpr double kTrustStopShare = 0.6;  // the voice's stop ends the line only after this share of the clip
		constexpr double kMaxOverrunS = 1.5;     // never longer than its clip by more than this
		constexpr auto kLipKeep = 2min;          // timings of a line whose turn never came are dropped
		constexpr auto kSubtitleLinger = 1500ms;

		double Seconds(core::GameClock::clock::duration a_d) { return std::chrono::duration<double>(a_d).count(); }
	}

	json Speech::Capability() const
	{
		// The game plays the clips ULANA stages in its own folder; the face moves from the phoneme timings, else the
		// envelope. No prepare_ms: nothing is made from the timings before the line starts.
		return { { "plays_audio", json::object() }, { "lipsync", { { "formats", { "envelope", "phonemes" } } } },
			{ "interrupt_speech", true } };
	}

	core::GameClock::time_point Speech::Now() const { return const_cast<Speech*>(this)->Ctx().clock.Now(); }

	void Speech::Answer(const char* a_type, std::int64_t a_lineId)
	{
		Link().Request(a_type, std::string_view(a_type) == "line_started" ? core::msg::LineStarted(a_lineId) : core::msg::LineFinished(a_lineId));
	}

	void Speech::Install(Context& a_ctx)
	{
		Feature::Install(a_ctx);
		Link().On("line_phonemes", [this](const json& d, const link::Envelope&) {
			if (auto p = core::msg::ParseLinePhonemes(d)) TakePhonemes(p->line_id, d);
		});
		Link().On("npc_line", [this](const json& d, const link::Envelope&) { Turn(d, false); });
		Link().On("player_line", [this](const json& d, const link::Envelope&) { Turn(d, true); });
		Link().On("stop_speech", [this](const json& d, const link::Envelope&) {
			const std::string who = d.value("who", "");
			if (who.empty()) return StopAll();
			const auto actor = Game().Find(who);
			std::erase_if(_waiting, [&](const Waiting& w) { return w.line.speaker == who; });
			std::erase_if(_playing, [&](Playing& p) {
				if (actor == game::kNoActor || p.actor != actor) return false;
				Finish(p);
				return true;
			});
		});
		// The last lines are still said after conversation_ended (ULANA often ends right after the last turn).
	}

	// line_phonemes {line_id, file | reason}, or a line's "phonemes". The file is read at once (a few KB): ULANA may
	// delete it after line_finished, and the line never waits for the disk.
	void Speech::TakePhonemes(std::int64_t a_lineId, const json& a_d)
	{
		auto p = core::msg::ParseLinePhonemes(a_d, a_lineId);
		if (!p) return;
		if (auto it = _lips.find(a_lineId); it != _lips.end() && it->second.track) return;  // already read
		Lips l;
		l.since = Now();
		if (!p->file.empty()) {
			std::string error;
			l.track = core::lip::Load(p->file, error);
			if (!l.track) {
				l.reason = "its file could not be read (" + error + ")";
				core::log::Warn("line {}: phoneme timings {}: {}", a_lineId, p->file, error);
			} else {
				core::log::Debug("line {}: phoneme timings, {} phonemes over {} ms ({})", a_lineId, l.track->keys.size(),
					l.track->durationMs, l.track->language);
			}
		} else {
			l.reason = p->reason;
		}
		_lips[a_lineId] = std::move(l);
	}

	// A line's turn: npc_line (part 1 carries the audio, the envelope and the phonemes; later parts are subtitles
	// only), or a voiced player_line, said by the player character.
	void Speech::Turn(const json& a_d, bool a_player)
	{
		auto line = a_player ? core::msg::ParsePlayerLine(a_d) : core::msg::ParseNpcLine(a_d);
		if (!line || !line->has_line_id || line->part != 1) return;
		if (a_player && line->audio.empty()) return;  // text only: a subtitle, nothing to say
		if (!line->phonemes.is_null()) TakePhonemes(line->line_id, line->phonemes);
		line->duration_s *= line->parts;
		_waiting.push_back({ std::move(*line), a_player, Now() });
		if (!Ctx().clock.Paused()) StartWaiting();  // at once, unless the game is paused (then when it resumes)
	}

	game::ActorId Speech::SpeakerOf(const Waiting& a_w) { return a_w.player ? Game().Host() : Game().Find(a_w.line.speaker); }

	// A line waits only while the game is paused. A line whose speaker is in the game's own dialogue is not played:
	// dropped with no answer, ULANA's reply interrupted. Lines start in order.
	void Speech::StartWaiting()
	{
		while (!_waiting.empty()) {
			Waiting w = std::move(_waiting.front());
			_waiting.pop_front();
			const auto actor = SpeakerOf(w);
			if (actor != game::kNoActor && Game().IsLoaded(actor) && Game().InGameDialogue(actor)) {
				core::log::Info("line {} by {}: not played, its speaker is in the game's own dialogue", w.line.line_id, w.line.speaker);
				_lips.erase(w.line.line_id);
				Interrupt();
				continue;
			}
			Start(w);
		}
	}

	void Speech::Skip(std::int64_t a_lineId, const std::string& a_speaker, const std::string& a_why)
	{
		core::log::Info("line {} by {} not spoken in game: {}", a_lineId, a_speaker, a_why);
		if (_onUnspoken) _onUnspoken(a_lineId);
		Answer("line_started", a_lineId);
		Answer("line_finished", a_lineId);
		_lips.erase(a_lineId);
	}

	void Speech::ChooseLips(Playing& a_p, Waiting& a_w)
	{
		const bool phonemes = Settings().Text(core::manifest::id::kLipsyncMethod) != core::manifest::kLipsyncEnvelope;
		auto it = _lips.find(a_w.line.line_id);
		if (phonemes && it != _lips.end() && it->second.track) {
			a_p.track = it->second.track;
		} else {
			if (phonemes) {
				const std::string reason = it != _lips.end() ? it->second.reason : "none";
				const std::string text = std::format("no phoneme timings ({}); the mouth follows the voice's loudness", reason);
				if (_toldReasons.insert(reason.substr(0, 20)).second) {
					core::log::Info("line {}: {}", a_w.line.line_id, text);
				} else {
					core::log::Debug("line {}: {}", a_w.line.line_id, text);
				}
			}
			a_p.envelope = std::move(a_w.line.envelope.values);
			a_p.rateHz = a_w.line.envelope.rate_hz;
		}
		if (it != _lips.end()) _lips.erase(it);
	}

	void Speech::Start(Waiting& a_w)
	{
		const auto& l = a_w.line;
		const auto actor = SpeakerOf(a_w);
		if (actor == game::kNoActor || (actor == Game().Host() && !a_w.player) || !Game().IsLoaded(actor)) {
			return Skip(l.line_id, l.speaker, "the speaker is not here");
		}
		std::error_code ec;
		if (l.audio.empty() || !std::filesystem::is_regular_file(std::filesystem::path(std::u8string(l.audio.begin(), l.audio.end())), ec)) {
			return Skip(l.line_id, l.speaker, "no clip");
		}
		Playing p;
		p.lineId = l.line_id;
		p.actor = actor;
		p.turn = a_w.received;
		p.durationS = core::WavFileDurationS(l.audio);
		if (p.durationS <= 0) p.durationS = std::max(l.duration_s, 1.0);
		ChooseLips(p, a_w);
		p.start = Now();
		std::string why;
		p.voice = Game().PlayVoice(actor, l.audio, why);
		if (p.voice == 0) return Skip(l.line_id, l.speaker, why);
		core::log::Debug("line {} by {}: {:.2f} s, lips: {}", p.lineId, l.speaker, p.durationS, p.track ? "phonemes" : "envelope");
		_playing.push_back(std::move(p));
		// line_started goes when the sound is heard (Watch).
	}

	// a_linger: the subtitle stays a moment (not when the line gives way to the game's own dialogue).
	void Speech::Finish(Playing& a_p, bool a_linger)
	{
		Game().MouthStop(a_p.actor);
		Game().ReleaseVoice(a_p.voice);
		a_p.voice = 0;
		if (a_linger) _justSpoke.push_back({ a_p.actor, a_p.lineId, Now() + kSubtitleLinger });
		if (!a_p.heard) Answer("line_started", a_p.lineId);  // never heard: ULANA still gets both, in order
		Answer("line_finished", a_p.lineId);
	}

	// Stopped before it was heard: no answer at all (ULANA drops it, it never was said).
	void Speech::Drop(Playing& a_p)
	{
		Game().MouthStop(a_p.actor);
		Game().ReleaseVoice(a_p.voice);
		a_p.voice = 0;
	}

	void Speech::Interrupt()
	{
		const auto now = core::GameClock::clock::now();
		if (now - _lastInterrupt < 1s) return;  // the rest of the same reply is dropped without asking again
		_lastInterrupt = now;
		core::log::Info("interrupt_speech sent");
		// No reason: the game's own dialogue speaks for itself.
		Link().Request("interrupt_speech", core::msg::InterruptSpeech(""));
	}

	void Speech::StopAll()
	{
		for (auto& p : _playing) Drop(p);
		_playing.clear();
		_waiting.clear();
		_lips.clear();
	}

	void Speech::Watch()
	{
		const auto now = Now();
		std::erase_if(_playing, [&](Playing& p) {
			const bool loaded = Game().IsLoaded(p.actor);
			// The game's own dialogue comes first: the line stops, ULANA's reply is interrupted.
			if (loaded && Game().InGameDialogue(p.actor)) {
				core::log::Info("line {}: stopped, the game's own dialogue comes first", p.lineId);
				if (p.heard) {
					Finish(p, false);
				} else {
					Drop(p);
				}
				Interrupt();
				return true;
			}
			const bool sound = Game().VoicePlaying(p.voice);
			if (!p.heard && sound && loaded) {
				// Heard: line_started, and the face moves from now (the timings count from the clip's first sample).
				p.heard = true;
				p.heardAt = now;
				Answer("line_started", p.lineId);
				if (p.track) {
					Game().MouthPhonemes(p.actor, p.track, now);
				} else {
					Game().MouthEnvelope(p.actor, std::move(p.envelope), p.rateHz, now);
				}
				core::log::Debug("line {}: heard {} ms after its turn", p.lineId,
					std::chrono::duration_cast<std::chrono::milliseconds>(now - p.turn).count());
			}
			if (sound) p.lastHeard = now;
			bool over = !loaded;
			if (p.heard) {
				// The sound stopped: the line is over. A stop well before the clip's end is not trusted (a handle that
				// blinks): the line then lasts its clip, unless the sound resumes.
				const double s = Seconds(now - p.heardAt);
				const bool stopped = !sound && Seconds(now - p.lastHeard) > 0.15;
				if (stopped && !p.stoppedEarly && s < p.durationS * kTrustStopShare) {
					p.stoppedEarly = true;
					core::log::Debug("line {}: its sound stopped at {:.2f} of {:.2f} s; waiting for the clip's end", p.lineId, s, p.durationS);
				}
				over = over || (stopped && (!p.stoppedEarly || s > p.durationS)) || s > p.durationS + kMaxOverrunS;
			} else if (Seconds(now - p.start) > kSoundWaitS) {
				core::log::Info("line {}: the game's sound did not start", p.lineId);
				if (_onUnspoken) _onUnspoken(p.lineId);  // its subtitle still shows, on its own timer
				over = true;
			}
			if (over) Finish(p);
			return over;
		});
	}

	void Speech::Tick(core::GameClock::time_point)
	{
		if (Ctx().clock.Paused()) return;  // the game's sounds pause too: nothing starts, ends or is watched
		std::vector<game::ActorId> participants;
		if (Roster().Running()) {
			for (const auto& who : Roster().All()) {
				if (auto a = Game().Find(who); a != game::kNoActor) participants.push_back(a);
			}
		}
		std::set<game::ActorId> saying;
		for (const auto& p : _playing) saying.insert(p.actor);
		if (!participants.empty() || !saying.empty()) Game().KeepQuiet(participants, saying);
		if (!_waiting.empty()) StartWaiting();
		if (!_playing.empty()) Watch();
		if (!_lips.empty()) {
			const auto now = Now();
			std::erase_if(_lips, [&](const auto& e) { return now - e.second.since > kLipKeep; });
		}
	}

	std::optional<Speech::Said> Speech::Current(game::ActorId a_actor)
	{
		if (a_actor == game::kNoActor) return std::nullopt;
		const auto now = Now();
		const Playing* playing = nullptr;
		for (const auto& p : _playing) {
			if (p.actor == a_actor) {
				playing = &p;
				break;
			}
		}
		if (playing && playing->heard) {
			const double s = Seconds(now - playing->heardAt);
			return Said{ playing->lineId, playing->durationS > 0 ? std::clamp(s / playing->durationS, 0.0, 1.0) : 0.0 };
		}
		std::erase_if(_justSpoke, [&](const JustSpoke& e) { return e.until < now; });
		for (auto it = _justSpoke.rbegin(); it != _justSpoke.rend(); ++it) {
			if (it->actor == a_actor) return Said{ it->lineId, 1.0 };  // its subtitle lingers
		}
		if (playing) return Said{ playing->lineId, 0.0 };
		return std::nullopt;
	}
}
