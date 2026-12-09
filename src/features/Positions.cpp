// SPDX-License-Identifier: MIT
#include "features/Positions.h"

#include <algorithm>
#include <set>

#include "core/Messages.h"

namespace features
{
	void Positions::Tick(core::GameClock::time_point a_now)
	{
		if (!Link().Connected() || !Roster().Running() || a_now < _next) return;
		const int hz = std::clamp(Settings().Int(core::manifest::id::kPositionsHz), 1, 10);
		_next = a_now + std::chrono::milliseconds(1000 / hz);
		if (!Game().HostReady()) return;
		const auto host = Game().Host();
		const auto head = Game().HeadPosition(host);
		if (!head) return;
		const double facing = Game().Facing(host);
		const auto camera = Game().CameraHeading();
		std::vector<core::msg::Position> entries;
		std::set<game::ActorId> seen;
		for (const auto& who : Roster().All()) {
			const auto a = Game().Find(who);
			if (a == game::kNoActor || a == host || !Game().IsLoaded(a) || !seen.insert(a).second) continue;
			const auto pos = Game().HeadPosition(a);
			if (!pos) continue;
			const core::Vec3 d = *pos - *head;
			core::msg::Position e;
			e.who = who;
			e.player = core::ToFrame(d, facing);
			if (camera) e.camera = core::ToFrame(d, *camera);
			e.distance_m = Game().DistanceM(host, a);
			entries.push_back(std::move(e));
		}
		if (!entries.empty()) Link().Positions(core::msg::Positions(entries));
	}
}
