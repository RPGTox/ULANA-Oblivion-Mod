// SPDX-License-Identifier: MIT
#include "features/Membership.h"

#include "core/Messages.h"

namespace features
{
	using core::json;
	using Kind = game::WorldEvent::Kind;
	constexpr int kTravelGraceS = 10;    // after a loading screen or a fast travel: followers are placed late
	constexpr int kMissingS = 3;         // a participant not loaded this long has left (cell transitions)
	constexpr int kFollowerMissingS = 30;  // a follower: they catch up through doors and after travel
	namespace texts = core::texts;

	void Membership::Install(Context& a_ctx)
	{
		Feature::Install(a_ctx);
		Game().SubscribeWorld([this](const game::WorldEvent& a_e) { OnWorld(a_e); });
	}

	void Membership::Clear()
	{
		_travelGrace = 0;
		_missing.clear();
		_followers.clear();
		_removing.clear();
	}

	void Membership::Remove(const std::string& a_who, const std::string& a_reason)
	{
		if (a_who.empty() || !_removing.insert(a_who).second) return;
		const auto id = Link().Request("remove_character", core::msg::RemoveCharacter({ a_who }, a_reason), [this, a_who](const json&) {
			_removing.erase(a_who);  // answered: done (character_removed follows) or ignored
		});
		if (!id) _removing.erase(a_who);
	}

	void Membership::End(const std::string& a_reason)
	{
		if (Roster().Running()) {
			Link().Request("end_conversation", core::msg::EndConversation(a_reason));
		}
	}

	void Membership::OnWorld(const game::WorldEvent& a_e)
	{
		if (!Roster().Running()) return;
		const auto host = Game().Host();
		switch (a_e.kind) {
		case Kind::kDeath:
			if (a_e.actor == host) {
				End(texts::Died(a_e.actor_name));
			} else if (const auto who = Roster().AddressesOf(Game().FactsOf(a_e.actor)); !who.empty()) {
				Remove(who.front(), texts::Killed(a_e.actor_name, a_e.other_name));
			}
			break;
		case Kind::kFastTravel:
			// The followers are placed beside the player a few seconds after the arrival: no removal meanwhile.
			_travelGrace = kTravelGraceS;
			_missing.clear();
			break;
		default:
			break;
		}
	}

	void Membership::Tick(core::GameClock::time_point a_now)
	{
		if (a_now < _next) return;
		_next = a_now + std::chrono::seconds(1);
		Check();
	}

	void Membership::Check()
	{
		if (!Roster().Running() || !Link().Connected() || !Game().HostReady()) {
			_missing.clear();
			return;
		}
		// Features tick on the wall clock: nothing is judged while the game is paused or loading (a fast travel's
		// loading screen moves the player first, the followers later), and not for a while after.
		if (Ctx().clock.Paused() || Game().InputBlocker() == "loading") {
			_travelGrace = kTravelGraceS;
			_missing.clear();
			return;
		}
		if (_travelGrace > 0) {
			--_travelGrace;
			return;
		}
		const auto host = Game().Host();
		const std::string playerName = Game().FactsOf(host).name;
		const double earshot = Settings().Float(core::manifest::id::kEarshotM);
		std::vector<std::pair<std::string, std::string>> remove;  // who, reason
		for (const auto& who : Roster().All()) {
			if (who == playerName || _removing.contains(who)) continue;
			const auto a = Game().Find(who);
			if (a == game::kNoActor || !Game().IsLoaded(a)) {
				if (++_missing[who] >= (_followers.contains(who) ? kFollowerMissingS : kMissingS)) {
					remove.emplace_back(who, texts::HasLeft(Roster().NameOf(who)));
				}
				continue;
			}
			_missing.erase(who);
			if (Game().FactsOf(a).follower) {
				_followers.insert(who);
			} else {
				_followers.erase(who);
			}
			if (a == host || Game().IsDead(a)) continue;  // a death is removed by its event, with the killer
			if (earshot > 0) {
				const double d = Game().DistanceM(host, a);
				if (d > earshot) remove.emplace_back(who, texts::OutOfEarshot(Game().NameOf(a)));
			}
		}
		for (const auto& [who, reason] : remove) {
			_missing.erase(who);
			_followers.erase(who);
			Remove(who, reason);
		}
	}
}
