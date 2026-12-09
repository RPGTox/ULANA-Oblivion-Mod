#pragma once
// SPDX-License-Identifier: MIT
//
// Lip sync data -> mouth shapes over time, with no game API (unit tested):
//  - ULANA's "phonemes" format: a line's .ulana.ls (word, phoneme and silence timings from ULANA's aligner, read
//    with the SDK's reader) -> weights of Oblivion's 16 speech phonemes;
//  - ULANA's "envelope": mouth-open values 0..1 at rate_hz from the voice's loudness.
// The game side writes the weights to the speaker's face.

#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace core::lip
{
	// Oblivion's speech phonemes, in the engine's order (the phoneme keyframe of BSFaceGenAnimationData, 0..15).
	enum Shape : int
	{
		kAah, kBigAah, kBMP, kChJSh, kDST, kEee, kEh, kFV, kI, kK, kN, kOh, kOohQ, kR, kTh, kW,
		kShapeCount
	};
	constexpr int kRest = -1;  // silence: the mouth at rest
	constexpr int kNext = -2;  // HH: the shape of the next phone of its word

	// ARPAbet symbol (no stress digit) -> shape (kRest / kNext; kRest when unknown).
	int ShapeOfArpabet(std::string_view a_phone);
	// ulana15 class -> shape (kRest for "sil" and unknown classes).
	int ShapeOfViseme(std::string_view a_viseme);

	struct Key
	{
		int startMs = 0;
		int endMs = 0;
		int shape = kRest;
	};

	struct Track
	{
		int durationMs = 0;
		std::string language;
		std::vector<Key> keys;  // the phonemes, in time order (silences are the gaps between them)
	};

	// Reads a .ulana.ls (UTF-8 path) with the SDK's reader. nullptr on a bad file (reason in a_error).
	std::shared_ptr<const Track> Load(const std::string& a_path, std::string& a_error);
	// The same from the file's text.
	std::shared_ptr<const Track> Parse(std::string_view a_text, std::string& a_error);

	constexpr double kBlendMs = 50.0;  // crossfade between two shapes (ULANA suggests 30..60 ms)

	using Weights = std::array<float, kShapeCount>;
	// The face a_ms after the clip's first sample. False once the line is over (all weights 0 then).
	bool WeightsAt(const Track& a_track, double a_ms, Weights& a_out);

	// The envelope's mouth opening a_t seconds after playback started, linear between values; < 0 once over.
	double EnvelopeAt(const std::vector<float>& a_values, double a_rateHz, double a_t);
}
