// SPDX-License-Identifier: MIT
#include "core/Session.h"

#include <cstdio>
#include <random>

namespace core
{
	std::string MakeSessionId(std::string_view a_prefix, std::uint64_t a_random)
	{
		char hex[16];
		std::snprintf(hex, sizeof(hex), "%010llx", static_cast<unsigned long long>(a_random & 0xFFFFFFFFFFull));
		return std::string(a_prefix) + hex;
	}

	std::string NewSessionId(std::string_view a_prefix)
	{
		std::random_device rd;
		const std::uint64_t v = (static_cast<std::uint64_t>(rd()) << 32) ^ rd();
		return MakeSessionId(a_prefix, v);
	}

	bool ValidSessionId(std::string_view a_id, std::string_view a_prefix)
	{
		if (a_id.size() != a_prefix.size() + 10 || a_id.substr(0, a_prefix.size()) != a_prefix) return false;
		for (char c : a_id.substr(a_prefix.size())) {
			if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
		}
		return true;
	}
}
