// SPDX-License-Identifier: MIT
#include "core/Facts.h"

#include <cmath>
#include <cstdio>

namespace core
{
	json ToJson(const Facts& a_f)
	{
		json j = json::object();
		j["name"] = a_f.name;
		j["gender"] = a_f.gender;
		if (!a_f.unique_id.empty()) j["unique_id"] = a_f.unique_id;
		if (!a_f.template_id.empty()) j["template_id"] = a_f.template_id;
		if (!a_f.race.empty()) j["race"] = a_f.race;
		if (!a_f.voice_hint.empty()) j["voice_hint"] = a_f.voice_hint;
		j["is_player"] = a_f.is_player;
		if (a_f.distance_m >= 0) j["distance_m"] = std::round(a_f.distance_m * 100.0) / 100.0;
		if (ValidTrust(a_f.trust)) j["trust"] = a_f.trust;
		if (auto blocks = ToJson(a_f.context); !blocks.empty()) j["context"] = std::move(blocks);
		return j;
	}

	json ToJson(const std::vector<ContextBlock>& a_blocks)
	{
		json blocks = json::array();
		for (const auto& b : a_blocks) {
			if (b.key.empty()) continue;
			json o{ { "key", b.key }, { "text", b.text } };
			if (b.priority) o["priority"] = *b.priority;
			if (b.ttl == "line" || b.ttl == "conversation") o["ttl"] = b.ttl;
			blocks.push_back(std::move(o));
		}
		return blocks;
	}

	std::string EquipmentText(const Equipment& a_e)
	{
		std::string out;
		auto part = [&](const char* a_label, const std::vector<std::string>& a_names) {
			std::string list;
			for (const auto& n : a_names) {
				if (n.empty()) continue;
				list += (list.empty() ? "" : ", ") + n;
			}
			if (list.empty()) return;
			out += (out.empty() ? "" : " ") + std::string(a_label) + ": " + list + ".";
		};
		part("Wearing", a_e.worn);
		part("Wielding", a_e.wielded);
		part("Holding", a_e.held);
		return out;
	}

	bool ValidTrust(std::string_view a_t)
	{
		return a_t == "stranger" || a_t == "acquaintance" || a_t == "friend" || a_t == "close_friend" || a_t == "lover" ||
		       a_t == "enemy";
	}

	namespace
	{
		bool ValidUtf8(std::string_view a_s)
		{
			std::size_t i = 0;
			while (i < a_s.size()) {
				const unsigned char c = static_cast<unsigned char>(a_s[i]);
				std::size_t n;
				if (c < 0x80) n = 0;
				else if ((c >> 5) == 0x6) n = 1;
				else if ((c >> 4) == 0xE) n = 2;
				else if ((c >> 3) == 0x1E) n = 3;
				else return false;
				if (n > 0 && i + n >= a_s.size()) return false;
				for (std::size_t k = 1; k <= n; ++k) {
					if ((static_cast<unsigned char>(a_s[i + k]) & 0xC0) != 0x80) return false;
				}
				i += n + 1;
			}
			return true;
		}

		void PutUtf8(std::string& a_out, std::uint32_t a_cp)
		{
			if (a_cp < 0x80) {
				a_out.push_back(static_cast<char>(a_cp));
			} else if (a_cp < 0x800) {
				a_out.push_back(static_cast<char>(0xC0 | (a_cp >> 6)));
				a_out.push_back(static_cast<char>(0x80 | (a_cp & 0x3F)));
			} else {
				a_out.push_back(static_cast<char>(0xE0 | (a_cp >> 12)));
				a_out.push_back(static_cast<char>(0x80 | ((a_cp >> 6) & 0x3F)));
				a_out.push_back(static_cast<char>(0x80 | (a_cp & 0x3F)));
			}
		}
	}

	std::string ToUtf8(std::string_view a_text)
	{
		if (ValidUtf8(a_text)) {
			return std::string(a_text);
		}
		// Windows-1252 0x80..0x9F; the rest of the high half is Latin-1.
		static constexpr std::uint16_t k1252[32] = { 0x20AC, 0xFFFD, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
			0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0xFFFD, 0x017D, 0xFFFD, 0xFFFD, 0x2018, 0x2019, 0x201C, 0x201D,
			0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0xFFFD, 0x017E, 0x0178 };
		std::string out;
		out.reserve(a_text.size() + 8);
		for (unsigned char c : a_text) {
			PutUtf8(out, c < 0x80 ? c : (c < 0xA0 ? k1252[c - 0x80] : c));
		}
		return out;
	}

	std::string SanitizeName(std::string_view a_name)
	{
		const std::string utf8 = ToUtf8(a_name);
		std::string out;
		out.reserve(utf8.size());
		for (unsigned char c : utf8) {
			if (c < 0x20 || c == 0x7F) continue;
			if (std::string_view("\\/:*?\"<>|").find(static_cast<char>(c)) != std::string_view::npos) continue;
			out.push_back(static_cast<char>(c));
		}
		const auto b = out.find_first_not_of(' ');
		if (b == std::string::npos) return {};
		out = out.substr(b, out.find_last_not_of(' ') - b + 1);
		// At most 100 characters (code points), never a UTF-8 sequence cut in two.
		std::size_t chars = 0;
		for (std::size_t i = 0; i < out.size(); ++i) {
			if ((static_cast<unsigned char>(out[i]) & 0xC0) == 0x80) continue;  // continuation byte
			if (++chars > 100) {
				out.resize(i);
				break;
			}
		}
		const auto e = out.find_last_not_of(' ');
		return e == std::string::npos ? std::string() : out.substr(0, e + 1);
	}

	std::string LocalFormId(std::uint32_t a_formId)
	{
		// Oblivion has no light plugins: the low 24 bits, whatever the load-order byte.
		const std::uint32_t local = a_formId & 0xFFFFFF;
		char buf[16];
		std::snprintf(buf, sizeof(buf), "%06X", local);
		return buf;
	}
}
