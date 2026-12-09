// SPDX-License-Identifier: MIT
#include "features/Characters.h"

#include <set>

#include "core/Address.h"
#include "core/Messages.h"
#include "core/WorldContext.h"

namespace features
{
	using core::json;

	namespace
	{
		std::string Signature(const std::vector<core::Facts>& a_list)
		{
			json s = json::array();
			for (const auto& f : a_list) {
				json k = core::ToJson(f);
				k.erase("distance_m");
				s.push_back(std::move(k));
			}
			return core::Dump(s);
		}
	}

	json Characters::Capability() const
	{
		return { { "voice_hint", true },
			{ "context",
				{ { "characters",
					json::array({ { { "key", core::kEquipmentKey },
						{ "description", "What the character wears and wields right now (armour, clothing, weapons, torch)." } } }) },
					// The world keys (WorldContext): one context object for both.
					{ "world", core::WorldDeclaration() } } } };
	}

	void Characters::Install(Context& a_ctx)
	{
		Feature::Install(a_ctx);
		Link().On("request_context", [this](const json&, const link::Envelope& a_env) {
			// The facts (and so the equipment) first, when they changed: ULANA goes on at the reply.
			if (Game().HostReady()) {
				const auto list = Collect();
				if (!list.empty() && Signature(list) != _last) SendNow();
			}
			// The world blocks (location, time, weather) are the reply's.
			Link().Reply("context_update", core::msg::ContextUpdate(_world.Current()), a_env.id);
		});
	}

	core::Facts Characters::FactsOf(game::ActorId a_actor)
	{
		auto f = Game().FactsOf(a_actor);
		if (f.name.empty()) return f;
		// Not gathered at all when switched off for this role. Nothing equipped: an empty text removes the block.
		if (Link().GetState().ContextEnabled(core::kEquipmentKey, f.is_player)) {
			f.context.push_back({ core::kEquipmentKey, core::EquipmentText(Game().EquipmentOf(a_actor)), std::nullopt, "" });
		}
		return f;
	}

	std::vector<core::Facts> Characters::Collect()
	{
		std::vector<core::Facts> out;
		std::set<game::ActorId> seen;
		auto push = [&](game::ActorId a) {
			if (a == game::kNoActor || !seen.insert(a).second) return;
			auto f = FactsOf(a);
			if (f.name.empty()) return;
			if (!f.is_player) Roster().RememberName(core::Who(f), f.name);
			out.push_back(std::move(f));
		};
		push(Game().Host());
		if (out.empty() || !out.front().is_player) return {};
		for (auto a : Game().Followers()) push(a);
		for (const auto& who : Roster().All()) {
			if (auto a = Game().Find(who); a != Game().Host()) push(a);
		}
		return out;
	}

	bool Characters::SendNow()
	{
		if (!Link().Running() || !Game().HostReady()) return false;
		auto list = Collect();
		if (list.empty()) return false;  // exactly one player: never a list without it
		_last = Signature(list);
		Link().Fact("characters_update", core::msg::CharactersUpdate(list));
		return true;
	}

	void Characters::OnSessionStart()
	{
		_last.clear();
		SendNow();
	}

	void Characters::OnConnected()
	{
		_last.clear();
		SendNow();
	}

	void Characters::Tick(core::GameClock::time_point a_now)
	{
		if (!Link().Connected() || a_now < _next) return;
		_next = a_now + std::chrono::seconds(2);
		if (!Game().HostReady()) return;
		const auto list = Collect();
		if (!list.empty() && Signature(list) != _last) SendNow();
	}
}
