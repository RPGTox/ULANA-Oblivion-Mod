#pragma once
// SPDX-License-Identifier: MIT
//
// Subtitles in the game's own subtitle field (welcome.game_subtitles: game_only (default) / both; overlay_only:
// none in game). A line said in game shows while its voice is heard, part by part (npc_line part / parts); a line
// that could not be said, and a text-only player line, shows on its own timer.

#include <deque>

#include "features/Speech.h"

namespace features
{
	class Subtitles final : public Feature
	{
	public:
		explicit Subtitles(Speech& a_speech) : _speech(a_speech) {}

		const char* Name() const override { return "Subtitles"; }
		core::json Capability() const override;
		void Install(Context& a_ctx) override;
		void OnSessionEnd() override { Clear(); }
		void OnDisconnected() override { Clear(); }
		void Tick(core::GameClock::time_point a_now) override;

	private:
		struct Part
		{
			std::string speaker, text;
			double seconds = 0;
		};
		struct Line
		{
			std::int64_t id = 0;
			std::string who;
			std::string speaker;  // the name shown
			bool player = false;
			std::vector<std::string> texts;
			std::vector<double> seconds;
			bool timed = false;  // not said in game: shown with the timed subtitles
		};

		bool InGame() const;
		void Show(const std::string& a_speaker, const std::string& a_text, double a_seconds);
		void Hide();
		void ShowNextPart();
		void ShowTimed(Line& a_line);
		void ShowSynced();
		void Unspoken(std::int64_t a_lineId);
		Line* LineById(std::int64_t a_id);
		void Keep(Line a_line);
		std::string DisplayName(const std::string& a_who);
		void Clear();

		Speech& _speech;
		bool _visible = false;
		core::GameClock::time_point _hideAt{};
		std::deque<Part> _parts;
		std::deque<Line> _lines;  // oldest first
		std::set<std::int64_t> _unspoken;  // reported before its npc_line was read
		std::int64_t _syncedId = 0;
		std::string _syncedText;
	};
}
