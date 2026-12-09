// SPDX-License-Identifier: MIT
#include "game/DialogueTopics.h"

#include <algorithm>
#include <format>

#include "core/Log.h"
#include "core/Manifest.h"
#include "game/Engine.h"
#include "game/UlanaForms.h"
#include "obse/GameObjects.h"

namespace game
{
	namespace
	{
		using namespace std::chrono_literals;
		constexpr auto kEvery = 1s;
	}

	void DialogueTopics::Install(features::Context& a_ctx)
	{
		Feature::Install(a_ctx);
		Settings().OnChanged([this](const std::vector<std::string>& a_changed) {
			if (std::find(a_changed.begin(), a_changed.end(), core::manifest::id::kAddDialogues) != a_changed.end()) ApplySetting();
		});
	}

	void DialogueTopics::OnSessionStart()
	{
		// A load: the faction as saved is not trusted (the conversation did not survive it), every actor is set again.
		_inFaction.clear();
		_topicsGiven = false;
		ApplySetting();
	}

	void DialogueTopics::ApplySetting()
	{
		const std::uint32_t global = Engine::UlanaFormId(forms::kAddDialoguesGlobal);
		if (!Engine::SetGlobal(global, Settings().Bool(core::manifest::id::kAddDialogues) ? 1.0f : 0.0f)) {
			core::log::Warn("ULANA.esp's ULANAAddDialogues not found: the ULANA dialogue lines stay as they were");
		}
	}

	void DialogueTopics::Tick(core::GameClock::time_point a_now)
	{
		if (a_now < _next || !Game().HostReady()) return;
		_next = a_now + kEvery;
		const std::uint32_t faction = Engine::UlanaFormId(forms::kParticipantFaction);
		if (faction == 0) return;  // ULANA.esp not active (Powers already said so)
		if (!_topicsGiven) {
			// The player knows both topics (harmless again on every load).
			_topicsGiven = true;
			for (std::uint32_t topic : { forms::kTalkTopic, forms::kLeaveTopic }) {
				Engine::RunConsole(std::format("AddTopic {:08X}", Engine::UlanaFormId(topic)));
			}
		}
		for (Actor* a : Engine::HighActors()) {
			if (!a || !Engine::Loaded(a)) continue;
			const std::uint32_t id = Engine::IdOf(a);
			const bool want = Roster().Running() && Roster().Contains(Game().FactsOf(id));
			auto it = _inFaction.find(id);
			if (it != _inFaction.end() && it->second == want) continue;
			// Rank 0 joins the faction, -1 leaves it.
			Engine::RunOn(a, std::format("SetFactionRank {:08X} {}", faction, want ? 0 : -1));
			_inFaction[id] = want;
		}
		if (_inFaction.size() > 2048) _inFaction.clear();
	}
}
