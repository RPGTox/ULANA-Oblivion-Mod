// SPDX-License-Identifier: MIT
#include "game/Powers.h"

#include <chrono>
#include <format>
#include <set>

#include "core/Log.h"
#include "game/Engine.h"

namespace game::Powers
{
	namespace
	{
		std::set<const void*> g_seen;  // the power effects already acted on, while they last
		bool g_warned = false;
		bool g_primed = false;  // after a load, effects already there (saved mid-cast) are not new casts
		// The game's script engine can refuse lines for a moment after a load: tried again, a few times.
		constexpr auto kRetryEvery = std::chrono::seconds(1);
		constexpr int kMaxTries = 30;
		int g_tries = 0;
		std::chrono::steady_clock::time_point g_nextTry{};

		std::optional<std::uint32_t> FormId(int a_index)
		{
			const auto mod = Engine::ModIndex(kPluginName);
			if (!mod) {
				if (!g_warned) core::log::Warn("{} is not active: the ULANA lesser powers are not available", kPluginName);
				g_warned = true;
				return std::nullopt;
			}
			return (static_cast<std::uint32_t>(*mod) << 24) | kLocalIds[a_index];
		}
	}

	bool Give(bool a_on)
	{
		if (!Engine::Player()) return false;
		const auto now = std::chrono::steady_clock::now();
		if (now < g_nextTry) return false;
		bool ran = true;
		for (int i = 0; i < 4; ++i) {
			const auto id = FormId(i);
			if (!id) return true;  // nothing to give: not an error the player can wait out
			if (Engine::PlayerHasSpell(*id) == a_on) continue;
			// The xOBSE console forms of AddSpell / RemoveSpell, without the game's message. Their result says
			// little: the spell list tells whether they ran.
			const std::string line = std::format("player.{} {:08X}", a_on ? "AddSpellNS" : "RemoveSpellNS", *id);
			Engine::RunConsole(line);
			if (Engine::PlayerHasSpell(*id) != a_on) {
				ran = false;
				if (g_tries + 1 >= kMaxTries) core::log::Warn("powers: \"{}\" did not change the spell list", line);
			}
		}
		if (!ran && ++g_tries < kMaxTries) {
			g_nextTry = now + kRetryEvery;
			return false;
		}
		if (ran) core::log::Info("lesser powers {}{}", a_on ? "given" : "taken", g_tries ? std::format(" (try {})", g_tries + 1) : "");
		g_tries = 0;
		g_nextTry = {};
		return true;
	}

	void Poll(const std::function<void(Command)>& a_fn)
	{
		const auto mod = Engine::ModIndex(kPluginName);
		if (!mod) return;
		std::set<const void*> present;
		for (const auto& [effect, spell] : Engine::PlayerEffects()) {
			if ((spell >> 24) != *mod) continue;
			for (int i = 0; i < 4; ++i) {
				if ((spell & 0xFFFFFF) != kLocalIds[i]) continue;
				present.insert(effect);
				if (g_seen.insert(effect).second && g_primed) {
					core::log::Info("power {} cast", i + 1);
					a_fn(static_cast<Command>(i + 1));
				}
			}
		}
		// Forget the effects that ended, so the same memory reused by a later cast counts again.
		std::erase_if(g_seen, [&](const void* e) { return !present.contains(e); });
		g_primed = true;
	}

	void Reset()
	{
		g_seen.clear();
		g_primed = false;
		g_tries = 0;
		g_nextTry = {};
	}
}
