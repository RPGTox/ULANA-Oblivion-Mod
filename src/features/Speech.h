#pragma once
// SPDX-License-Identifier: MIT
//
// The game plays the voices (plays_audio) and the mod moves the faces (lipsync: phonemes, else the envelope).
//
// ULANA stages each line's .wav and its phoneme timings (.ulana.ls, in line_phonemes and in the line's
// "phonemes"). At a line's turn (npc_line part 1, or a voiced player_line) the clip plays from the speaker
// (GameAdapter::PlayVoice). line_started goes the moment the sound is heard, line_finished when it ends; a line
// that cannot play gets both at once and its subtitle shows on its own timer.
//
// The game's own dialogue comes first (interrupt_speech): a speaker in the dialogue menu with the player, or
// saying a quest / scene line, stops its ULANA line (a line never heard gets no answer: ULANA keeps only the lines
// heard), and ULANA's current reply is interrupted. While the game is paused nothing starts, ends or is watched
// (its sounds pause too; ULANA's timers wait).

#include <deque>
#include <optional>
#include <unordered_map>

#include "core/Messages.h"
#include "features/Feature.h"

namespace features
{
	class Speech final : public Feature
	{
	public:
		const char* Name() const override { return "Speech"; }
		core::json Capability() const override;
		void Install(Context& a_ctx) override;
		void OnSessionEnd() override { StopAll(); }
		void OnDisconnected() override { StopAll(); }
		void Tick(core::GameClock::time_point a_now) override;

		// What a_actor is heard saying: its line and how far (share of the clip; 1 while the subtitle lingers after
		// its end). A line not heard yet counts (progress 0) only when no earlier line of that speaker lingers.
		struct Said
		{
			std::int64_t lineId = 0;
			double progress = 0;
		};
		std::optional<Said> Current(game::ActorId a_actor);
		// ULANA's current reply stops where it is (interrupt_speech, once a second at most).
		void Interrupt();
		// Lines that could not be said: the subtitles show them on their own timer.
		void OnUnspoken(std::function<void(std::int64_t)> a_fn) { _onUnspoken = std::move(a_fn); }

	private:
		struct Lips
		{
			std::shared_ptr<const core::lip::Track> track;
			std::string reason;
			core::GameClock::time_point since{};
		};
		struct Waiting
		{
			core::msg::Line line;
			bool player = false;
			core::GameClock::time_point received{};
		};
		struct Playing
		{
			std::int64_t lineId = 0;
			game::ActorId actor = game::kNoActor;
			game::VoiceId voice = 0;
			core::GameClock::time_point turn{}, start{}, heardAt{}, lastHeard{};
			double durationS = 0;
			std::shared_ptr<const core::lip::Track> track;
			std::vector<float> envelope;
			double rateHz = 0;
			bool heard = false;
			bool stoppedEarly = false;
		};
		struct JustSpoke
		{
			game::ActorId actor = game::kNoActor;
			std::int64_t lineId = 0;
			core::GameClock::time_point until{};
		};

		core::GameClock::time_point Now() const;
		void TakePhonemes(std::int64_t a_lineId, const core::json& a_phonemes);
		void Turn(const core::json& a_data, bool a_player);
		game::ActorId SpeakerOf(const Waiting& a_w);
		void StartWaiting();
		void Start(Waiting& a_w);
		void Skip(std::int64_t a_lineId, const std::string& a_speaker, const std::string& a_why);
		void ChooseLips(Playing& a_p, Waiting& a_w);
		void Finish(Playing& a_p, bool a_linger = true);
		void Drop(Playing& a_p);
		void Watch();
		void StopAll();
		void Answer(const char* a_type, std::int64_t a_lineId);

		std::unordered_map<std::int64_t, Lips> _lips;
		std::set<std::string> _toldReasons;
		std::deque<Waiting> _waiting;
		std::vector<Playing> _playing;
		std::vector<JustSpoke> _justSpoke;
		core::GameClock::time_point _lastInterrupt{};
		std::function<void(std::int64_t)> _onUnspoken;
	};
}
