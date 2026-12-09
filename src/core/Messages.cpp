// SPDX-License-Identifier: MIT
#include "core/Messages.h"

#include <algorithm>
#include <cmath>

namespace core::msg
{
	namespace
	{
		double R2(double a_v) { return std::round(a_v * 100.0) / 100.0; }

		json Xyz(const Vec3& a_v) { return json{ { "x", R2(a_v.x) }, { "y", R2(a_v.y) }, { "z", R2(a_v.z) } }; }

		json List(const std::vector<Facts>& a_characters)
		{
			json list = json::array();
			for (const auto& f : a_characters) list.push_back(ToJson(f));
			return list;
		}

		std::string Str(const json& a_d, const char* a_key)
		{
			auto it = a_d.find(a_key);
			return it != a_d.end() && it->is_string() ? it->get<std::string>() : std::string();
		}

		std::optional<std::int64_t> Int(const json& a_d, const char* a_key)
		{
			auto it = a_d.find(a_key);
			if (it == a_d.end() || !it->is_number_integer()) return std::nullopt;
			return it->get<std::int64_t>();
		}

		std::optional<Line> ParseLine(const json& a_d, bool a_needId)
		{
			if (!a_d.is_object()) return std::nullopt;
			Line l;
			if (auto id = Int(a_d, "line_id")) {
				l.line_id = *id;
				l.has_line_id = true;
			} else if (a_needId) {
				return std::nullopt;
			}
			l.speaker = Str(a_d, "speaker");
			l.text = Str(a_d, "text");
			l.audio = Str(a_d, "audio");
			l.part = static_cast<int>(Int(a_d, "part").value_or(1));
			l.parts = std::max(1, static_cast<int>(Int(a_d, "parts").value_or(1)));
			if (auto it = a_d.find("duration_s"); it != a_d.end() && it->is_number()) l.duration_s = it->get<double>();
			if (auto env = a_d.find("envelope"); env != a_d.end() && env->is_object()) {
				if (auto r = env->find("rate_hz"); r != env->end() && r->is_number()) l.envelope.rate_hz = r->get<double>();
				if (auto v = env->find("values"); v != env->end() && v->is_array()) {
					for (const auto& x : *v) {
						if (x.is_number()) l.envelope.values.push_back(x.get<float>());
					}
				}
			}
			if (auto ph = a_d.find("phonemes"); ph != a_d.end() && ph->is_object()) l.phonemes = *ph;
			return l;
		}
	}

	json CharactersUpdate(const std::vector<Facts>& a_characters) { return json{ { "characters", List(a_characters) } }; }

	json ContextUpdate(const std::vector<ContextBlock>& a_blocks, const std::string& a_character)
	{
		json d{ { "blocks", ToJson(a_blocks) } };
		if (!a_character.empty()) d["character"] = a_character;
		return d;
	}

	json AddCharacter(const std::vector<Facts>& a_characters) { return json{ { "characters", List(a_characters) } }; }

	json RemoveCharacter(const std::vector<std::string>& a_who, const std::string& a_reason)
	{
		json d{ { "who", a_who } };
		if (!a_reason.empty()) d["reason"] = a_reason;
		return d;
	}

	json EndConversation(const std::string& a_reason)
	{
		json d = json::object();
		if (!a_reason.empty()) d["reason"] = a_reason;
		return d;
	}

	json GameSession(const std::string& a_session, bool a_reportsSaves)
	{
		return json{ { "game_session", a_session }, { "reports_saves", a_reportsSaves } };
	}

	json GameSaved(const std::string& a_saveId, double a_timeMs) { return json{ { "save_id", a_saveId }, { "time", a_timeMs } }; }

	json GamePaused(bool a_paused) { return json{ { "paused", a_paused } }; }

	json InputState(bool a_allowed, const std::string& a_reason)
	{
		json d{ { "allowed", a_allowed } };
		if (!a_allowed && !a_reason.empty()) d["reason"] = a_reason;
		return d;
	}

	json Positions(const std::vector<Position>& a_entries)
	{
		json list = json::array();
		bool allCamera = !a_entries.empty();
		for (const auto& p : a_entries) {
			json e{ { "who", p.who }, { "player", Xyz(p.player) } };
			if (p.camera) e["camera"] = Xyz(*p.camera);
			if (p.distance_m >= 0) e["distance_m"] = R2(p.distance_m);
			allCamera = allCamera && p.camera.has_value();
			list.push_back(std::move(e));
		}
		// "camera" only while every entry carries its camera position (ULANA would keep stale ones otherwise).
		return json{ { "entries", list }, { "reference", allCamera ? "camera" : "player" } };
	}

	json GameEvent(const std::string& a_text, const std::string& a_kind) { return json{ { "text", a_text }, { "kind", a_kind } }; }

	json ExternalGameEvent(const std::string& a_text, const std::string& a_kind, const std::string& a_source, bool a_react)
	{
		return json{ { "text", a_text }, { "kind", a_kind }, { "source", a_source.empty() ? std::string("unknown") : a_source },
			{ "react", a_react } };
	}

	json VanillaLine(const std::string& a_speaker, const std::string& a_text, const std::string& a_listener)
	{
		json d{ { "speaker", a_speaker }, { "text", a_text } };
		if (!a_listener.empty()) d["listener"] = a_listener;
		return d;
	}

	json ActionResult(const std::string& a_action, const std::string& a_actor, bool a_success, const std::string& a_reason)
	{
		json d{ { "action", a_action }, { "actor", a_actor }, { "success", a_success } };
		if (!a_reason.empty()) d["reason"] = a_reason;
		return d;
	}

	json DisplayMode(bool a_exclusiveFullscreen) { return json{ { "exclusive_fullscreen", a_exclusiveFullscreen } }; }

	json Target(const std::optional<std::string>& a_who) { return json{ { "who", a_who ? json(*a_who) : json(nullptr) } }; }

	json LineStarted(std::int64_t a_lineId) { return json{ { "line_id", a_lineId } }; }
	json LineFinished(std::int64_t a_lineId) { return json{ { "line_id", a_lineId } }; }

	json InterruptSpeech(const std::string& a_reason)
	{
		json d = json::object();
		if (!a_reason.empty()) d["reason"] = a_reason;
		return d;
	}

	std::optional<Line> ParseNpcLine(const json& a_d)
	{
		auto l = ParseLine(a_d, true);
		if (!l || l->speaker.empty()) return std::nullopt;
		return l;
	}

	std::optional<Line> ParsePlayerLine(const json& a_d) { return ParseLine(a_d, false); }

	std::optional<LinePhonemes> ParseLinePhonemes(const json& a_d, std::optional<std::int64_t> a_lineId)
	{
		if (!a_d.is_object()) return std::nullopt;
		LinePhonemes p;
		if (a_lineId) {
			p.line_id = *a_lineId;
		} else if (auto id = Int(a_d, "line_id")) {
			p.line_id = *id;
		} else {
			return std::nullopt;
		}
		p.file = Str(a_d, "file");
		p.reason = Str(a_d, "reason");
		if (p.file.empty() && p.reason.empty()) p.reason = "none";
		return p;
	}

	std::optional<ActionRequest> ParseAction(const json& a_d)
	{
		if (!a_d.is_object()) return std::nullopt;
		ActionRequest a{ Str(a_d, "action"), Str(a_d, "actor") };
		if (a.action.empty() || a.actor.empty()) return std::nullopt;
		return a;
	}

	std::optional<Notification> ParseNotification(const json& a_d)
	{
		if (!a_d.is_object()) return std::nullopt;
		Notification n{ Str(a_d, "severity"), Str(a_d, "text") };
		if (n.text.empty()) return std::nullopt;
		return n;
	}

	Result ParseResult(const json& a_d)
	{
		Result r;
		r.code = Str(a_d, "code");
		if (auto it = a_d.find("items"); it != a_d.end() && it->is_array()) {
			for (const auto& i : *it) {
				if (i.is_object()) r.items.emplace_back(Str(i, "who"), Str(i, "code"));
			}
		}
		return r;
	}
}
