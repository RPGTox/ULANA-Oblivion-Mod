#pragma once
// SPDX-License-Identifier: MIT
//
// Voice clips ULANA staged (a PCM .wav: RIFF "fmt " + "data" chunks): their length, and their samples for the
// game's own playback.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace core
{
	// Length in seconds of a PCM .wav held in memory; < 0 when it is not one.
	double WavDurationS(std::string_view a_bytes);
	// The same for a file (UTF-8 path); < 0 when it cannot be read or is not a .wav.
	double WavFileDurationS(const std::string& a_utf8Path);

	// The format and samples of an integer PCM .wav (format tag 1, or WAVE_FORMAT_EXTENSIBLE with a PCM sub-format).
	struct PcmWav
	{
		std::uint16_t channels = 0;
		std::uint32_t sampleRate = 0;
		std::uint16_t bitsPerSample = 0;
		std::uint16_t blockAlign = 0;
		std::string_view data;  // inside the bytes given to ParsePcmWav (truncated to whole frames)
	};
	std::optional<PcmWav> ParsePcmWav(std::string_view a_bytes);
	// The whole file (UTF-8 path); empty when it cannot be read.
	std::string ReadFileBytes(const std::string& a_utf8Path);
}
