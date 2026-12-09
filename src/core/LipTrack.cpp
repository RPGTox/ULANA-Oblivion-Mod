// SPDX-License-Identifier: MIT
#include "core/LipTrack.h"

#include <algorithm>
#include <cmath>

#include "ulana_ls.h"

namespace core::lip
{
	namespace
	{
		struct Map
		{
			std::string_view name;
			int shape;
		};

		// ARPAbet label -> speech phoneme (the FaceGen set Oblivion shares with its successors).
		constexpr Map kArpabet[] = {
			{ "AA", kBigAah }, { "AE", kAah }, { "AH", kAah }, { "AY", kAah }, { "AW", kAah },
			{ "EH", kEh }, { "EY", kEh }, { "IH", kI }, { "IY", kEee }, { "Y", kEee },
			{ "AO", kOh }, { "OW", kOh }, { "OY", kOh }, { "UH", kOohQ }, { "UW", kOohQ }, { "W", kW },
			{ "ER", kR }, { "R", kR }, { "B", kBMP }, { "M", kBMP }, { "P", kBMP }, { "F", kFV }, { "V", kFV },
			{ "TH", kTh }, { "DH", kTh }, { "D", kDST }, { "T", kDST }, { "S", kDST }, { "Z", kDST },
			{ "K", kK }, { "G", kK }, { "NG", kK }, { "L", kN }, { "N", kN },
			{ "CH", kChJSh }, { "JH", kChJSh }, { "SH", kChJSh }, { "ZH", kChJSh }, { "HH", kNext },
		};

		// The ulana15 classes (any phoneset).
		constexpr Map kVisemes[] = {
			{ "sil", kRest }, { "PP", kBMP }, { "FF", kFV }, { "TH", kTh }, { "DD", kDST }, { "kk", kK },
			{ "CH", kChJSh }, { "SS", kDST }, { "nn", kN }, { "RR", kR }, { "aa", kAah }, { "E", kEh },
			{ "ih", kI }, { "oh", kOh }, { "ou", kOohQ },
		};

		// How far each shape goes at its peak (FaceGen's morphs at 1.0 are caricatures; vanilla .lip curves rarely
		// reach it). Closures (BMP, FV) go furthest: a half-closed mouth reads as no closure.
		constexpr float kPeak[kShapeCount] = {
			0.65f,  // Aah
			0.50f,  // BigAah (AA, as in "hard", "chaos": wide open in game, kept moderate)
			1.00f,  // BMP
			0.80f,  // ChJSh
			0.60f,  // DST
			0.70f,  // Eee
			0.70f,  // Eh
			0.85f,  // FV
			0.65f,  // I
			0.50f,  // K
			0.55f,  // N
			0.80f,  // Oh
			0.80f,  // OohQ
			0.60f,  // R
			0.65f,  // Th
			0.80f,  // W
		};

		std::shared_ptr<const Track> FromFile(const ulana_ls_file* a_f)
		{
			auto t = std::make_shared<Track>();
			t->durationMs = a_f->duration_ms;
			t->language = a_f->language ? a_f->language : "";
			const bool arpabet = a_f->phoneset && std::string_view(a_f->phoneset) == "arpabet";
			// Phonemes word by word: HH takes the next phone of its word (none: the mouth stays at rest).
			std::vector<std::size_t> word;  // indices in t->keys of the current word's phonemes
			auto closeWord = [&] {
				for (std::size_t i = word.size(); i-- > 0;) {
					auto& k = t->keys[word[i]];
					if (k.shape == kNext) k.shape = i + 1 < word.size() ? t->keys[word[i + 1]].shape : kRest;
				}
				word.clear();
			};
			for (int i = 0; i < a_f->entry_count; ++i) {
				const auto& e = a_f->entries[i];
				if (e.kind != 'p') {
					closeWord();  // a word or a silence begins
					continue;
				}
				int shape = arpabet ? ShapeOfArpabet(e.label ? e.label : "") : kRest;
				if (shape == kRest && !arpabet) shape = ShapeOfViseme(e.viseme ? e.viseme : "");
				if (shape == kRest && arpabet && e.label && std::string_view(e.label) != "SIL") {
					shape = ShapeOfViseme(e.viseme ? e.viseme : "");  // a symbol the table does not know: its class
				}
				word.push_back(t->keys.size());
				t->keys.push_back({ e.start_ms, e.end_ms, shape });
			}
			closeWord();
			std::erase_if(t->keys, [](const Key& k) { return k.shape < 0; });
			return t;
		}
	}

	int ShapeOfArpabet(std::string_view a_phone)
	{
		while (!a_phone.empty() && a_phone.back() >= '0' && a_phone.back() <= '9') a_phone.remove_suffix(1);
		for (const auto& m : kArpabet) {
			if (m.name == a_phone) return m.shape;
		}
		return kRest;
	}

	int ShapeOfViseme(std::string_view a_viseme)
	{
		for (const auto& m : kVisemes) {
			if (m.name == a_viseme) return m.shape;
		}
		return kRest;
	}

	std::shared_ptr<const Track> Load(const std::string& a_path, std::string& a_error)
	{
		char err[256]{};
		ulana_ls_file* f = ulana_ls_load(a_path.c_str(), err, sizeof(err));
		if (!f) {
			a_error = err[0] ? err : "unreadable";
			return nullptr;
		}
		auto t = FromFile(f);
		ulana_ls_free(f);
		return t;
	}

	std::shared_ptr<const Track> Parse(std::string_view a_text, std::string& a_error)
	{
		char err[256]{};
		ulana_ls_file* f = ulana_ls_parse(a_text.data(), a_text.size(), err, sizeof(err));
		if (!f) {
			a_error = err[0] ? err : "unreadable";
			return nullptr;
		}
		auto t = FromFile(f);
		ulana_ls_free(f);
		return t;
	}

	bool WeightsAt(const Track& a_track, double a_ms, Weights& a_out)
	{
		a_out.fill(0.0f);
		if (a_ms > a_track.durationMs + kBlendMs) {
			return false;
		}
		// Each phoneme fades in over kBlendMs centred on its start and out over kBlendMs centred on its end: two
		// neighbours crossfade (their weights add up to 1), a phoneme next to a silence fades from / to rest.
		const double half = kBlendMs / 2.0;
		// Keys are in time order: start at the first one that can still matter.
		auto it = std::lower_bound(a_track.keys.begin(), a_track.keys.end(), a_ms - half,
			[](const Key& k, double t) { return k.endMs < t; });
		for (; it != a_track.keys.end() && it->startMs - half <= a_ms; ++it) {
			const double in = (a_ms - (it->startMs - half)) / kBlendMs;
			const double out = ((it->endMs + half) - a_ms) / kBlendMs;
			const double w = std::clamp(std::min(in, out), 0.0, 1.0);
			if (w > 0) a_out[it->shape] = static_cast<float>(std::min(1.0, a_out[it->shape] + w));
		}
		for (int s = 0; s < kShapeCount; ++s) a_out[s] *= kPeak[s];
		return true;
	}

	double EnvelopeAt(const std::vector<float>& a_values, double a_rateHz, double a_t)
	{
		if (a_values.empty() || a_rateHz <= 0 || a_t * a_rateHz >= static_cast<double>(a_values.size())) {
			return -1.0;
		}
		if (a_t <= 0) {
			return std::clamp(static_cast<double>(a_values.front()), 0.0, 1.0);
		}
		const double pos = a_t * a_rateHz;
		const std::size_t i = static_cast<std::size_t>(pos);
		const double a = a_values[i];
		const double b = i + 1 < a_values.size() ? a_values[i + 1] : 0.0;  // the mouth closes after the last value
		return std::clamp(a + (b - a) * (pos - static_cast<double>(i)), 0.0, 1.0);
	}
}
