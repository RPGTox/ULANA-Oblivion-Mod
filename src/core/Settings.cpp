// SPDX-License-Identifier: MIT
#include "core/Settings.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace core
{
	using manifest::Type;

	Settings::Settings()
	{
		for (const auto& s : manifest::Settings()) {
			_values[s.id] = s.default_value;
		}
	}

	std::vector<std::string> Settings::Reset()
	{
		std::vector<std::string> changed;
		for (const auto& s : manifest::Settings()) {
			if (_values[s.id] != s.default_value) {
				_values[s.id] = s.default_value;
				changed.push_back(s.id);
			}
		}
		Notify(changed);
		return changed;
	}

	std::vector<std::string> Settings::Apply(const json& a_s)
	{
		std::vector<std::string> changed;
		if (!a_s.is_object()) return changed;
		for (const auto& [id, value] : a_s.items()) {
			const auto* def = manifest::FindSetting(id);
			if (!def) continue;  // a setting of another mod version
			if (Set(*def, value)) changed.push_back(def->id);
		}
		Notify(changed);
		return changed;
	}

	std::vector<std::string> Settings::Assign(const json& a_s)
	{
		const auto before = _values;
		for (const auto& s : manifest::Settings()) _values[s.id] = s.default_value;
		if (a_s.is_object()) {
			for (const auto& [id, value] : a_s.items()) {
				if (const auto* def = manifest::FindSetting(id)) Set(*def, value);
			}
		}
		std::vector<std::string> changed;
		for (const auto& s : manifest::Settings()) {
			auto it = before.find(s.id);
			if (it == before.end() || it->second != _values[s.id]) changed.push_back(s.id);
		}
		Notify(changed);
		return changed;
	}

	bool Settings::Set(const manifest::Setting& a_def, const json& a_value)
	{
		json v;
		switch (a_def.type) {
		case Type::kBool:
			if (!a_value.is_boolean()) return false;
			v = a_value;
			break;
		case Type::kInt:
		case Type::kFloat:
			{
				if (!a_value.is_number()) return false;
				double d = a_value.get<double>();
				if (!std::isfinite(d)) return false;
				if (a_def.min) d = std::max(d, *a_def.min);
				if (a_def.max) d = std::min(d, *a_def.max);
				v = a_def.type == Type::kInt ? json(static_cast<int>(std::lround(d))) : json(d);
				break;
			}
		case Type::kChoice:
			if (!a_value.is_string() ||
				std::find(a_def.options.begin(), a_def.options.end(), a_value.get<std::string>()) == a_def.options.end()) {
				return false;
			}
			v = a_value;
			break;
		case Type::kText:
		case Type::kKey:
			if (!a_value.is_string()) return false;
			v = a_value;
			break;
		}
		auto& cur = _values[a_def.id];
		if (cur == v) return false;
		cur = std::move(v);
		return true;
	}

	void Settings::OnChanged(Listener a_listener) { _listeners.push_back(std::move(a_listener)); }

	void Settings::Notify(const std::vector<std::string>& a_changed)
	{
		if (a_changed.empty()) return;
		for (auto& l : _listeners) {
			try {
				l(a_changed);
			} catch (const std::exception& e) {
				log::Error("settings listener: {}", e.what());
			}
		}
	}

	const json& Settings::Value(std::string_view a_id) const
	{
		static const json null;
		auto it = _values.find(a_id);
		return it != _values.end() ? it->second : null;
	}

	bool Settings::Bool(std::string_view a_id) const
	{
		const auto& v = Value(a_id);
		return v.is_boolean() && v.get<bool>();
	}

	int Settings::Int(std::string_view a_id) const
	{
		const auto& v = Value(a_id);
		return v.is_number() ? static_cast<int>(std::lround(v.get<double>())) : 0;
	}

	double Settings::Float(std::string_view a_id) const
	{
		const auto& v = Value(a_id);
		return v.is_number() ? v.get<double>() : 0.0;
	}

	const std::string& Settings::Text(std::string_view a_id) const
	{
		static const std::string empty;
		const auto& v = Value(a_id);
		return v.is_string() ? v.get_ref<const std::string&>() : empty;
	}

	json Settings::ToJson() const
	{
		json j = json::object();
		for (const auto& [id, v] : _values) j[id] = v;
		return j;
	}

	namespace
	{
		std::string Lower(std::string_view a_s)
		{
			std::string out(a_s);
			std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return out;
		}
	}

	std::vector<std::string> BlacklistEntries(std::string_view a_text)
	{
		std::vector<std::string> out;
		std::size_t start = 0;
		while (start <= a_text.size()) {
			const auto semi = a_text.find(';', start);
			const auto part = a_text.substr(start, semi == std::string_view::npos ? std::string_view::npos : semi - start);
			const auto b = part.find_first_not_of(" \t\r\n");
			if (b != std::string_view::npos) {
				out.push_back(Lower(part.substr(b, part.find_last_not_of(" \t\r\n") - b + 1)));
			}
			if (semi == std::string_view::npos) break;
			start = semi + 1;
		}
		return out;
	}

	bool Blacklisted(std::string_view a_line, const std::vector<std::string>& a_entries)
	{
		if (a_entries.empty()) return false;
		const std::string low = Lower(a_line);
		return std::any_of(a_entries.begin(), a_entries.end(), [&](const std::string& e) { return low.find(e) != std::string::npos; });
	}
}
