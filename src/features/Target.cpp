// SPDX-License-Identifier: MIT
#include "features/Target.h"

#include "core/Address.h"
#include "core/Messages.h"

namespace features
{
	using core::json;

	void Target::Install(Context& a_ctx)
	{
		Feature::Install(a_ctx);
		Link().On("get_target", [this](const json&, const link::Envelope& a_env) {
			const bool dialogueFirst = Settings().Text(core::manifest::id::kTargetMode) != core::manifest::kTargetCrosshairOnly;
			std::optional<std::string> who;
			if (const auto t = Game().Target(dialogueFirst); t != game::kNoActor) {
				if (const auto f = Game().FactsOf(t); !f.name.empty()) who = core::Who(f);
			}
			Link().Reply("target", core::msg::Target(who), a_env.id);
		});
	}
}
