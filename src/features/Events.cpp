// SPDX-License-Identifier: MIT
#include "features/Events.h"

#include "core/Manifest.h"
#include "core/Messages.h"

namespace features
{
	using core::json;
	using Kind = game::WorldEvent::Kind;
	namespace kind = core::manifest::kind;
	namespace texts = core::texts;

	json Events::Capability() const
	{
		json events = json::array();
		for (const auto& e : core::manifest::EventKinds()) {
			events.push_back({ { "kind", e.kind }, { "description", e.description }, { "react", e.react } });
		}
		return { { "events", events } };
	}

	void Events::Install(Context& a_ctx)
	{
		Feature::Install(a_ctx);
		Game().SubscribeWorld([this](const game::WorldEvent& a_e) { OnWorld(a_e); });
	}

	bool Events::Throttled(const std::string& a_key, std::chrono::seconds a_every)
	{
		const auto now = core::GameClock::clock::now();
		auto it = _throttle.find(a_key);
		if (it != _throttle.end() && now - it->second < a_every) return true;
		if (_throttle.size() > 512) _throttle.clear();
		_throttle[a_key] = now;
		return false;
	}

	void Events::Send(const std::string& a_text, const char* a_kind)
	{
		if (a_text.empty() || !Link().GetState().Tracked(a_kind)) return;
		Link().Request("game_event", core::msg::GameEvent(a_text, a_kind));
	}

	bool Events::Participant(game::ActorId a_actor)
	{
		return a_actor != game::kNoActor && Roster().Contains(Game().FactsOf(a_actor));
	}

	bool Events::Involved(game::ActorId a_actor)
	{
		return a_actor != game::kNoActor && (a_actor == Game().Host() || Participant(a_actor));
	}

	void Events::OnWorld(const game::WorldEvent& a_e)
	{
		if (!Link().Connected() || !Roster().Running()) return;
		const auto& s = Link().GetState();
		switch (a_e.kind) {
		case Kind::kDeath:
			if (a_e.actor == Game().Host()) return;  // the conversation ends (Membership)
			if (Participant(a_e.actor)) {
				Send(texts::Killed(a_e.actor_name, a_e.other_name), kind::kParticipantDeath);
			} else if (s.Tracked(kind::kParticipantKill) && !a_e.other_name.empty() && Involved(a_e.other)) {
				Send(a_e.what.empty() ? std::format("{} killed {}.", a_e.other_name, a_e.actor_name) :
				                        std::format("{} killed {} with {}.", a_e.other_name, a_e.actor_name, a_e.what),
					kind::kParticipantKill);
			}
			break;
		case Kind::kHit:
			if (!s.Tracked(kind::kParticipantHit) || (!Involved(a_e.actor) && !Involved(a_e.other))) return;
			if (Throttled(std::format("hit:{:X}:{:X}", a_e.other, a_e.actor), std::chrono::seconds(5))) return;
			// The attacker is not always known (a trap, a fall, damage over time): then only the wound is told.
			if (a_e.other_name.empty()) {
				Send(std::format("{} is hurt.", a_e.actor_name), kind::kParticipantHit);
			} else {
				// Never with what: the weapon is not told for a hit.
				Send(std::format("{} hits {}.", a_e.other_name, a_e.actor_name), kind::kParticipantHit);
			}
			break;
		case Kind::kCombatStart:
			if (!Participant(a_e.actor) || Throttled(std::format("combat:{:X}", a_e.actor), std::chrono::seconds(10))) return;
			Send(a_e.other_name.empty() ? std::format("{} starts fighting!", a_e.actor_name) :
			                              std::format("{} starts fighting {}!", a_e.actor_name, a_e.other_name),
				kind::kCombat);
			break;
		case Kind::kCombatEnd:
			if (Participant(a_e.actor)) Send(std::format("{} is no longer fighting.", a_e.actor_name), kind::kCombat);
			break;
		case Kind::kLocation:
			if (a_e.actor == Game().Host() && !a_e.what.empty()) {
				Send(std::format("{} arrives at {}.", a_e.actor_name, a_e.what), kind::kLocation);
			}
			break;
		case Kind::kFastTravel:
			break;  // the arrival is told by kLocation; the conversation goes on (Membership)
		}
	}
}
