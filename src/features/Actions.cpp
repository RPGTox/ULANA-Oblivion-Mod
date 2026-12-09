// SPDX-License-Identifier: MIT
#include "features/Actions.h"

#include <algorithm>

#include "core/Manifest.h"
#include "core/Messages.h"

namespace features
{
	using core::json;

	json Actions::Capability() const { return { { "actions", core::manifest::Actions() } }; }

	void Actions::Install(Context& a_ctx)
	{
		Feature::Install(a_ctx);
		Link().On("action", [this](const json& d, const link::Envelope& e) { OnAction(d, e); });
	}

	void Actions::OnAction(const json& a_data, const link::Envelope& a_env)
	{
		const auto req = core::msg::ParseAction(a_data);
		if (!req) {
			core::log::Warn("action skipped (malformed): {}", core::Dump(a_data));
			return;
		}
		const std::string id = a_env.id;
		const std::string action = req->action;
		const std::string actorWho = req->actor;
		const auto actor = Game().Find(actorWho);
		const std::string name = actor != game::kNoActor ? Game().NameOf(actor) : Roster().NameOf(actorWho);
		auto fail = [this, id, action, actorWho, name](const std::string& a_detail) {
			core::log::Info("action {} by {} not done: {}", action, actorWho, a_detail);
			Link().Reply("action_result", core::msg::ActionResult(action, actorWho, false, core::texts::CannotDoThatNow(name)), id);
		};
		const auto& declared = core::manifest::Actions();
		if (std::find(declared.begin(), declared.end(), action) == declared.end()) return fail("not an action of this mod");
		if (!Link().GetState().ActionEnabled(action)) return fail("turned off in ULANA");
		if (actor == game::kNoActor || actor == Game().Host()) return fail("the character is not here");
		if (Game().IsDead(actor)) return fail("the character is dead");
		Game().PerformAction(action, actor, [this, id, action, actorWho, fail](bool a_ok, const std::string& a_detail) {
			if (!a_ok) return fail(a_detail);
			Link().Reply("action_result", core::msg::ActionResult(action, actorWho, true, ""), id);
		});
	}
}
