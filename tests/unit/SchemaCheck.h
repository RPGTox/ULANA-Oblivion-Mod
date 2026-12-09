#pragma once
// SPDX-License-Identifier: MIT
//
// A small JSON Schema (draft-07) checker for the keywords ULANA's protocol schemas use: type, properties, required,
// additionalProperties, enum, const, items, min/maxItems, min/maxLength, minimum, maximum, pattern, not, oneOf,
// anyOf, allOf and local $ref (#/definitions/...). Other keywords are ignored. Returns "" when valid, else the first
// problem with its path.

#include <regex>
#include <string>

#include "core/Log.h"

namespace schema
{
	using core::json;

	inline std::size_t CodePoints(const std::string& a_s)
	{
		std::size_t n = 0;
		for (unsigned char c : a_s) n += (c & 0xC0) != 0x80;
		return n;
	}

	inline bool IsType(const json& a_v, const std::string& a_t)
	{
		if (a_t == "object") return a_v.is_object();
		if (a_t == "array") return a_v.is_array();
		if (a_t == "string") return a_v.is_string();
		if (a_t == "boolean") return a_v.is_boolean();
		if (a_t == "null") return a_v.is_null();
		if (a_t == "number") return a_v.is_number();
		if (a_t == "integer") return a_v.is_number_integer() || (a_v.is_number_float() && a_v.get<double>() == static_cast<double>(static_cast<long long>(a_v.get<double>())));
		return false;
	}

	inline std::string Check(const json& a_v, const json& a_s, const json& a_root, const std::string& a_path = "$")
	{
		if (a_s.is_boolean()) return a_s.get<bool>() ? "" : a_path + ": not allowed";
		if (!a_s.is_object()) return "";
		if (auto r = a_s.find("$ref"); r != a_s.end()) {
			const std::string ref = r->get<std::string>();
			const std::string prefix = "#/definitions/";
			if (ref.rfind(prefix, 0) != 0) return a_path + ": unsupported $ref " + ref;
			return Check(a_v, a_root["definitions"][ref.substr(prefix.size())], a_root, a_path);
		}
		if (auto t = a_s.find("type"); t != a_s.end()) {
			bool ok = false;
			if (t->is_string()) {
				ok = IsType(a_v, t->get<std::string>());
			} else {
				for (const auto& x : *t) ok = ok || IsType(a_v, x.get<std::string>());
			}
			if (!ok) return a_path + ": type should be " + t->dump();
		}
		if (auto e = a_s.find("enum"); e != a_s.end()) {
			bool ok = false;
			for (const auto& x : *e) ok = ok || x == a_v;
			if (!ok) return a_path + ": " + a_v.dump() + " not in " + e->dump();
		}
		if (auto c = a_s.find("const"); c != a_s.end() && *c != a_v) return a_path + ": should be " + c->dump();
		if (a_v.is_string()) {
			const auto s = a_v.get<std::string>();
			if (auto m = a_s.find("minLength"); m != a_s.end() && CodePoints(s) < m->get<std::size_t>()) return a_path + ": too short";
			if (auto m = a_s.find("maxLength"); m != a_s.end() && CodePoints(s) > m->get<std::size_t>()) return a_path + ": too long";
			if (auto p = a_s.find("pattern"); p != a_s.end()) {
				if (!std::regex_search(s, std::regex(p->get<std::string>(), std::regex::ECMAScript))) return a_path + ": does not match " + p->get<std::string>();
			}
		}
		if (a_v.is_number()) {
			const double d = a_v.get<double>();
			if (auto m = a_s.find("minimum"); m != a_s.end() && d < m->get<double>()) return a_path + ": below minimum";
			if (auto m = a_s.find("maximum"); m != a_s.end() && d > m->get<double>()) return a_path + ": above maximum";
		}
		if (a_v.is_array()) {
			if (auto m = a_s.find("minItems"); m != a_s.end() && a_v.size() < m->get<std::size_t>()) return a_path + ": too few items";
			if (auto m = a_s.find("maxItems"); m != a_s.end() && a_v.size() > m->get<std::size_t>()) return a_path + ": too many items";
			if (auto it = a_s.find("items"); it != a_s.end() && it->is_object()) {
				for (std::size_t i = 0; i < a_v.size(); ++i) {
					if (auto e = Check(a_v[i], *it, a_root, a_path + "[" + std::to_string(i) + "]"); !e.empty()) return e;
				}
			}
		}
		if (a_v.is_object()) {
			if (auto req = a_s.find("required"); req != a_s.end()) {
				for (const auto& k : *req) {
					if (!a_v.contains(k.get<std::string>())) return a_path + ": missing " + k.get<std::string>();
				}
			}
			const auto props = a_s.find("properties");
			for (const auto& [k, v] : a_v.items()) {
				if (props != a_s.end() && props->contains(k)) {
					if (auto e = Check(v, (*props)[k], a_root, a_path + "." + k); !e.empty()) return e;
				} else if (auto add = a_s.find("additionalProperties"); add != a_s.end()) {
					if (auto e = Check(v, *add, a_root, a_path + "." + k); !e.empty()) return e;
				}
			}
		}
		if (auto n = a_s.find("not"); n != a_s.end() && Check(a_v, *n, a_root, a_path).empty()) return a_path + ": matches a forbidden form";
		if (auto all = a_s.find("allOf"); all != a_s.end()) {
			for (const auto& x : *all) {
				if (auto e = Check(a_v, x, a_root, a_path); !e.empty()) return e;
			}
		}
		if (auto any = a_s.find("anyOf"); any != a_s.end()) {
			bool ok = false;
			for (const auto& x : *any) ok = ok || Check(a_v, x, a_root, a_path).empty();
			if (!ok) return a_path + ": matches none of anyOf";
		}
		if (auto one = a_s.find("oneOf"); one != a_s.end()) {
			int n = 0;
			for (const auto& x : *one) n += Check(a_v, x, a_root, a_path).empty();
			if (n != 1) return a_path + ": matches " + std::to_string(n) + " of oneOf (needs exactly 1)";
		}
		return "";
	}
}
