// SPDX-License-Identifier: MIT
#include "core/Roster.h"

namespace core
{
	void Roster::Started(const json& a_participants)
	{
		_running = true;
		_who.clear();
		if (a_participants.is_array()) {
			for (const auto& p : a_participants) {
				if (p.is_string() && !p.get<std::string>().empty()) _who.insert(p.get<std::string>());
			}
		}
	}

	void Roster::Ended()
	{
		_running = false;
		_who.clear();
		_names.clear();
	}

	void Roster::Added(const std::string& a_who)
	{
		if (a_who.empty()) return;
		_running = true;
		_who.insert(a_who);
	}

	void Roster::Removed(const std::string& a_who) { _who.erase(a_who); }

	bool Roster::Contains(const Facts& a_f) const
	{
		return (!a_f.unique_id.empty() && _who.contains(a_f.unique_id)) || (!a_f.name.empty() && _who.contains(a_f.name));
	}

	std::vector<std::string> Roster::AddressesOf(const Facts& a_f) const
	{
		std::vector<std::string> out;
		if (!_running) return out;
		if (!a_f.name.empty() && _who.contains(a_f.name)) out.push_back(a_f.name);
		if (!a_f.unique_id.empty() && _who.contains(a_f.unique_id)) out.push_back(a_f.unique_id);
		return out;
	}

	void Roster::RememberName(const std::string& a_who, const std::string& a_name)
	{
		if (a_who.empty() || a_name.empty()) return;
		if (_names.size() > 256) _names.clear();
		_names[a_who] = a_name;
	}

	std::string Roster::NameOf(const std::string& a_who) const
	{
		auto it = _names.find(a_who);
		return it != _names.end() ? it->second : a_who;
	}
}
