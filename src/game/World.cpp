// SPDX-License-Identifier: MIT
#include "game/World.h"

#include "core/Facts.h"
#include "game/Combat.h"
#include "game/Engine.h"
#include "obse/GameObjects.h"

namespace game
{
	namespace
	{
		using namespace std::chrono_literals;
		constexpr auto kEvery = 250ms;
		constexpr auto kCalm = 1500ms;     // out of combat this long before its end is told
		constexpr float kHurtPoints = 1.0f;  // less than this is regeneration noise
		constexpr auto kBlowCounts = 3s;     // a blow this recent explains a wound or a death
		constexpr std::size_t kMaxBlows = 256;

		std::string Shown(Actor* a_actor)
		{
			const std::string n = core::SanitizeName(Engine::Name(a_actor));
			return n.empty() ? "Someone" : n;
		}
	}

	void World::Reset()
	{
		Combat::Clear();
		_blows.clear();
		_deathTold.clear();
		_seen.clear();
		_place.clear();
		_primed = false;
		_loading = false;
	}

	const World::Blow* World::RecentBlow(ActorId a_actor, core::GameClock::time_point a_now) const
	{
		const auto it = _blows.find(a_actor);
		if (it == _blows.end() || a_now - it->second.at > kBlowCounts) return nullptr;
		return &it->second;
	}

	void World::Attribute(WorldEvent& a_e, core::GameClock::time_point a_now) const
	{
		const Blow* b = RecentBlow(a_e.actor, a_now);
		if (!b) return;
		if (b->attacker != kNoActor && a_e.other == kNoActor) {
			if (Actor* by = Engine::ActorById(b->attacker)) {
				a_e.other = b->attacker;
				a_e.other_name = Shown(by);
			}
		}
		// The weapon only for a death: a hit never says what it was dealt with.
		if (a_e.kind == WorldEvent::Kind::kDeath && b->weapon != 0 && a_e.what.empty()) {
			a_e.what = Engine::FormNameById(b->weapon);
		}
	}

	void World::ReadMarks(core::GameClock::time_point a_now, const Sink& a_sink)
	{
		for (const auto& m : Combat::Drain()) {
			if (!_primed) continue;  // nothing is told before the baseline
			if (_blows.size() > kMaxBlows) _blows.clear();
			switch (m.kind) {
			case Combat::Mark::Kind::kHit:
				if (m.other != 0) {
					auto& b = _blows[m.actor];
					if (b.attacker != m.other) b.weapon = 0;
					b.attacker = m.other;
					b.at = a_now;
				}
				break;
			case Combat::Mark::Kind::kHitWith:
				{
					auto& b = _blows[m.actor];
					b.weapon = m.other;
					b.at = a_now;
					break;
				}
			case Combat::Mark::Kind::kDeath:
				{
					Actor* victim = Engine::ActorById(m.actor);
					if (!victim || _deathTold.contains(m.actor)) break;
					_deathTold.insert(m.actor);
					WorldEvent e{ WorldEvent::Kind::kDeath };
					e.actor = m.actor;
					e.actor_name = Shown(victim);
					if (Actor* killer = Engine::ActorById(m.other); killer && m.other != m.actor) {
						e.other = m.other;
						e.other_name = Shown(killer);
					}
					Attribute(e, a_now);
					a_sink(e);
					break;
				}
			}
		}
	}

	void World::Tick(core::GameClock::time_point a_now, const Sink& a_sink)
	{
		auto player = Engine::Player();
		if (!player) return;
		// A loading screen inside the session (fast travel, a door, a carriage): reported once the world is back.
		const bool loading = Engine::LoadingOpen();
		if (_loading && !loading && _primed) {
			WorldEvent e{ WorldEvent::Kind::kFastTravel };
			e.actor = Engine::IdOf(player);
			e.actor_name = Shown(player);
			a_sink(e);
		}
		_loading = loading;
		ReadMarks(a_now, a_sink);
		if (loading || a_now < _next) return;
		_next = a_now + kEvery;

		std::vector<Actor*> actors = Engine::HighActors();
		actors.push_back(player);
		std::unordered_map<ActorId, Seen> next;
		for (Actor* a : actors) {
			if (!a || !Engine::Loaded(a)) continue;
			const ActorId id = Engine::IdOf(a);
			Seen now;
			now.dead = Engine::Dead(a);
			now.health = Engine::Health(a);
			now.combat = !now.dead && Engine::InCombat(a);
			auto it = _seen.find(id);
			if (it != _seen.end() && _primed) {
				const Seen& was = it->second;
				now.told = was.told;
				now.calmSince = was.calmSince;
				WorldEvent e;
				e.actor = id;
				e.actor_name = Shown(a);
				if (now.dead && !was.dead) {
					if (!_deathTold.contains(id)) {
						e.kind = WorldEvent::Kind::kDeath;
						Attribute(e, a_now);
						a_sink(e);
					}
				} else if (!now.dead && was.health - now.health >= kHurtPoints && (now.combat || was.combat)) {
					e.kind = WorldEvent::Kind::kHit;
					Attribute(e, a_now);
					a_sink(e);
				}
				if (!now.dead) _deathTold.erase(id);  // resurrected: a later death is news again
				e.other = kNoActor;
				e.other_name.clear();
				e.what.clear();
				if (now.combat && !was.told) {
					now.told = true;
					e.kind = WorldEvent::Kind::kCombatStart;
					if (Actor* t = Engine::CombatTarget(a)) {
						e.other = Engine::IdOf(t);
						e.other_name = Shown(t);
					}
					a_sink(e);
				}
				if (now.combat) {
					now.calmSince = {};
				} else if (now.told) {
					if (now.calmSince == core::GameClock::time_point{}) now.calmSince = a_now;
					if (a_now - now.calmSince >= kCalm && !now.dead) {
						now.told = false;
						e.kind = WorldEvent::Kind::kCombatEnd;
						e.other = kNoActor;
						e.other_name.clear();
						a_sink(e);
					}
				}
			} else {
				now.told = now.combat && _primed;  // a fight already going on when first seen is not news
			}
			next[id] = now;
		}
		_seen.swap(next);

		const std::string place = Engine::PlaceName();
		if (_primed && place != _place && !place.empty()) {
			WorldEvent e{ WorldEvent::Kind::kLocation };
			e.actor = Engine::IdOf(player);
			e.actor_name = Shown(player);
			e.what = place;
			a_sink(e);
		}
		_place = place;
		_primed = true;
	}
}
