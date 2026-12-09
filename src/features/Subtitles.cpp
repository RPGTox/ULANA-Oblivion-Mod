// SPDX-License-Identifier: MIT
#include "features/Subtitles.h"

#include <algorithm>

#include "core/Manifest.h"

namespace features
{
	using core::json;

	namespace
	{
		constexpr std::size_t kKeepLines = 32;

		// The part of a line said at a_progress (0..1 of the clip), parts weighted by their duration (their length
		// when ULANA gave none).
		const std::string& PartAt(const std::vector<std::string>& a_texts, const std::vector<double>& a_seconds, double a_progress)
		{
			std::vector<double> w(a_texts.size());
			double total = 0;
			for (std::size_t i = 0; i < w.size(); ++i) {
				w[i] = a_seconds[i] > 0 ? a_seconds[i] : static_cast<double>(a_texts[i].size() + 1);
				total += w[i];
			}
			double at = std::clamp(a_progress, 0.0, 1.0) * total;
			for (std::size_t i = 0; i + 1 < w.size(); ++i) {
				if (at < w[i]) return a_texts[i];
				at -= w[i];
			}
			return a_texts.back();
		}
	}

	json Subtitles::Capability() const
	{
		return { { "subtitles", { { "max_chars", core::manifest::kSubtitleMaxChars }, { "player_lines", true } } } };
	}

	bool Subtitles::InGame() const { return const_cast<Subtitles*>(this)->Link().GetState().GameSubtitles() != "overlay_only"; }

	std::string Subtitles::DisplayName(const std::string& a_who)
	{
		if (a_who.empty()) return a_who;
		if (const auto a = Game().Find(a_who); a != game::kNoActor) return Game().NameOf(a);
		return Roster().NameOf(a_who);
	}

	void Subtitles::Show(const std::string& a_speaker, const std::string& a_text, double a_seconds)
	{
		if (!InGame() || a_text.empty()) return;  // ULANA's overlay shows them
		Game().ShowSubtitle(a_speaker, a_text);
		_visible = true;
		const double s = std::clamp(a_seconds, 1.5, 30.0) + 0.4;
		_hideAt = core::GameClock::clock::now() + std::chrono::milliseconds(static_cast<int>(s * 1000));
	}

	void Subtitles::Hide()
	{
		if (_visible) {
			_visible = false;
			Game().HideSubtitle();
		}
	}

	void Subtitles::Clear()
	{
		_parts.clear();
		_lines.clear();
		_unspoken.clear();
		_syncedId = 0;
		_syncedText.clear();
		Hide();
	}

	void Subtitles::ShowNextPart()
	{
		if (_parts.empty()) return;
		Part p = std::move(_parts.front());
		_parts.pop_front();
		Show(p.speaker, p.text, p.seconds);
	}

	Subtitles::Line* Subtitles::LineById(std::int64_t a_id)
	{
		for (auto& l : _lines) {
			if (l.id == a_id) return &l;
		}
		return nullptr;
	}

	void Subtitles::ShowTimed(Line& a_line)
	{
		a_line.timed = true;
		_parts.clear();
		for (std::size_t i = 0; i < a_line.texts.size(); ++i) _parts.push_back({ a_line.speaker, a_line.texts[i], a_line.seconds[i] });
		ShowNextPart();
	}

	void Subtitles::Unspoken(std::int64_t a_lineId)
	{
		if (auto l = LineById(a_lineId)) {
			ShowTimed(*l);
		} else if (_unspoken.size() < 64) {
			_unspoken.insert(a_lineId);
		}
	}

	void Subtitles::Keep(Line a_line)
	{
		std::erase_if(_lines, [&](const Line& l) { return l.id == a_line.id; });
		_lines.push_back(std::move(a_line));
		while (_lines.size() > kKeepLines) _lines.pop_front();
		if (_unspoken.erase(_lines.back().id) != 0) ShowTimed(_lines.back());
	}

	void Subtitles::Install(Context& a_ctx)
	{
		Feature::Install(a_ctx);
		_speech.OnUnspoken([this](std::int64_t a_id) { Unspoken(a_id); });
		Link().OnStateChanged([this] {
			if (!InGame()) Hide();
		});
		// npc_line: kept until the game says it (Speech); it shows with its voice.
		Link().On("npc_line", [this](const json& d, const link::Envelope&) {
			const auto l = core::msg::ParseNpcLine(d);
			if (!l) return;
			if (l->part == 1) {
				Keep({ l->line_id, l->speaker, DisplayName(l->speaker), false, { l->text }, { l->duration_s } });
			} else if (auto line = LineById(l->line_id)) {
				line->texts.push_back(l->text);
				line->seconds.push_back(l->duration_s);
				if (line->timed) _parts.push_back({ line->speaker, l->text, l->duration_s });
			}
		});
		Link().On("player_line", [this](const json& d, const link::Envelope&) {
			const auto l = core::msg::ParsePlayerLine(d);
			if (!l) return;
			if (l->has_line_id && !l->audio.empty()) {
				// Voiced: the player character says it (Speech); shown with its voice.
				Keep({ l->line_id, l->speaker, DisplayName(l->speaker), true, { l->text }, { l->duration_s } });
				return;
			}
			_parts.clear();
			Show(DisplayName(l->speaker), l->text, 1.5 + static_cast<double>(l->text.size()) / 15.0);
		});
		Link().On("stop_speech", [this](const json&, const link::Envelope&) { Clear(); });
		// The last lines are still said after the end: their texts stay for their subtitle.
		Link().On("conversation_ended", [this](const json&, const link::Envelope&) {
			_parts.clear();
			_unspoken.clear();
			Hide();
		});
	}

	// Every line said in game, NPCs' and the player's, shows while its voice is heard, part by part. A speaker's
	// subtitle is the line Speech says it is heard saying, never simply the latest one.
	void Subtitles::ShowSynced()
	{
		if (!InGame()) return;
		const Line* now = nullptr;
		double progress = 0;
		for (auto it = _lines.rbegin(); it != _lines.rend() && !now; ++it) {
			if (it->timed || it->texts.empty()) continue;
			const auto actor = it->player ? Game().Host() : Game().Find(it->who);
			const auto said = _speech.Current(actor);
			if (said && said->progress > 0.0) {
				if (const Line* l = LineById(said->lineId); l && !l->texts.empty()) {
					now = l;
					progress = said->progress;
				}
			}
		}
		if (!now) {
			if (_syncedId != 0) {
				_syncedId = 0;
				_syncedText.clear();
				Hide();
			}
			return;
		}
		const std::string& text = PartAt(now->texts, now->seconds, progress);
		if (_syncedId != now->id || _syncedText != text) {
			_syncedId = now->id;
			_syncedText = text;
			Show(now->speaker, text, 30.0);  // hidden when the voice ends, not by the timer
		}
	}

	void Subtitles::Tick(core::GameClock::time_point a_now)
	{
		if (_visible && _syncedId == 0 && a_now >= _hideAt) {
			if (_parts.empty()) {
				Hide();
			} else {
				ShowNextPart();
			}
		}
		ShowSynced();
	}
}
