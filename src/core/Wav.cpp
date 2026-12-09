// SPDX-License-Identifier: MIT
#include "core/Wav.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace core
{
	namespace
	{
		std::uint32_t U32(std::string_view a_b, std::size_t o)
		{
			return static_cast<std::uint32_t>(static_cast<unsigned char>(a_b[o])) |
			       static_cast<std::uint32_t>(static_cast<unsigned char>(a_b[o + 1])) << 8 |
			       static_cast<std::uint32_t>(static_cast<unsigned char>(a_b[o + 2])) << 16 |
			       static_cast<std::uint32_t>(static_cast<unsigned char>(a_b[o + 3])) << 24;
		}

		std::uint16_t U16(std::string_view a_b, std::size_t o)
		{
			return static_cast<std::uint16_t>(static_cast<unsigned char>(a_b[o]) | static_cast<unsigned char>(a_b[o + 1]) << 8);
		}
	}

	double WavDurationS(std::string_view a_b)
	{
		auto u32 = [&](std::size_t o) { return U32(a_b, o); };
		if (a_b.size() < 12 || a_b.substr(0, 4) != "RIFF" || a_b.substr(8, 4) != "WAVE") {
			return -1.0;
		}
		std::uint32_t byteRate = 0;
		for (std::size_t o = 12; o + 8 <= a_b.size();) {
			const auto id = a_b.substr(o, 4);
			const std::uint32_t len = u32(o + 4);
			if (id == "fmt " && len >= 16 && o + 8 + 12 <= a_b.size()) {
				byteRate = u32(o + 8 + 8);
			} else if (id == "data") {
				if (byteRate == 0) {
					return -1.0;
				}
				const std::size_t have = a_b.size() - (o + 8);
				return static_cast<double>(std::min<std::size_t>(len, have)) / byteRate;
			}
			o += 8 + static_cast<std::size_t>(len) + (len & 1);
		}
		return -1.0;
	}

	double WavFileDurationS(const std::string& a_utf8Path)
	{
		const std::string bytes = ReadFileBytes(a_utf8Path);
		return bytes.empty() ? -1.0 : WavDurationS(bytes);
	}

	std::string ReadFileBytes(const std::string& a_utf8Path)
	{
		std::ifstream in(std::filesystem::path(std::u8string(a_utf8Path.begin(), a_utf8Path.end())), std::ios::binary);
		if (!in) {
			return {};
		}
		return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
	}

	std::optional<PcmWav> ParsePcmWav(std::string_view a_b)
	{
		if (a_b.size() < 12 || a_b.substr(0, 4) != "RIFF" || a_b.substr(8, 4) != "WAVE") {
			return std::nullopt;
		}
		PcmWav w;
		bool fmt = false;
		for (std::size_t o = 12; o + 8 <= a_b.size();) {
			const auto id = a_b.substr(o, 4);
			const std::uint32_t len = U32(a_b, o + 4);
			const std::size_t body = o + 8;
			if (id == "fmt " && len >= 16 && body + 16 <= a_b.size()) {
				std::uint16_t tag = U16(a_b, body);
				// WAVE_FORMAT_EXTENSIBLE: the sub-format's first two bytes give the real tag.
				if (tag == 0xFFFE && len >= 40 && body + 26 <= a_b.size()) tag = U16(a_b, body + 24);
				if (tag != 1) return std::nullopt;
				w.channels = U16(a_b, body + 2);
				w.sampleRate = U32(a_b, body + 4);
				w.blockAlign = U16(a_b, body + 12);
				w.bitsPerSample = U16(a_b, body + 14);
				fmt = w.channels > 0 && w.sampleRate > 0 && w.blockAlign > 0 &&
				      (w.bitsPerSample == 8 || w.bitsPerSample == 16 || w.bitsPerSample == 24 || w.bitsPerSample == 32);
			} else if (id == "data") {
				if (!fmt) return std::nullopt;
				std::size_t have = std::min<std::size_t>(len, a_b.size() - body);
				have -= have % w.blockAlign;
				w.data = a_b.substr(body, have);
				return w;
			}
			o = body + static_cast<std::size_t>(len) + (len & 1);
		}
		return std::nullopt;
	}
}
