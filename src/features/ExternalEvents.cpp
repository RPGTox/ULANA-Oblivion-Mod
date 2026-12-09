// SPDX-License-Identifier: MIT
#include "features/ExternalEvents.h"

#include "core/Messages.h"

namespace features
{
	namespace
	{
		struct Api
		{
			const char* event;
			bool react;
			bool interrupt;
		};
		constexpr Api kApi[] = {
			{ "RoleplayEvent", false, false },
			{ "RoleplayEventNeedingReaction", true, false },
			{ "RoleplayEventNeedingImmediateReaction", true, true },
		};
	}

	void ExternalEvents::Install(Context& a_ctx)
	{
		Feature::Install(a_ctx);
		Game().SubscribeModEvents([this](const game::ModEvent& a_e) { OnModEvent(a_e); });
	}

	void ExternalEvents::OnModEvent(const game::ModEvent& a_e)
	{
		for (const auto& api : kApi) {
			if (a_e.name != api.event) continue;
			if (a_e.text.empty() || !Link().Connected() || !Roster().Running()) return;
			if (!Link().GetState().ExternalEvents()) {
				core::log::Debug("external event {} from {} dropped (turned off in ULANA)", a_e.name, a_e.source);
				return;
			}
			core::log::Info("external event {} from {}: {}", a_e.name, a_e.source.empty() ? "unknown" : a_e.source, a_e.text);
			if (api.interrupt && _speech) _speech->Interrupt();
			Link().Request("game_event", core::msg::ExternalGameEvent(a_e.text, a_e.name, a_e.source, api.react));
			return;
		}
	}
}
