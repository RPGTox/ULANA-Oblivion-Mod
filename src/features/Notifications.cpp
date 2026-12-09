// SPDX-License-Identifier: MIT
#include "features/Notifications.h"

#include "core/Messages.h"

namespace features
{
	using core::json;

	void Notifications::Install(Context& a_ctx)
	{
		Feature::Install(a_ctx);
		Link().On("notification", [this](const json& d, const link::Envelope&) {
			if (const auto n = core::msg::ParseNotification(d)) Game().Notify("ULANA: " + n->text);
		});
	}
}
