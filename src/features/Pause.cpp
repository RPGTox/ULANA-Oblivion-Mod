// SPDX-License-Identifier: MIT
#include "features/Pause.h"

#include "core/Manifest.h"

namespace features
{
	core::json Pause::Capability() const
	{
		// Declared only when the game can stop its time for ULANA.
		if (!const_cast<Pause*>(this)->Game().CanFreeze()) return nullptr;
		return { { "pause", { { "max_s", core::manifest::kPauseMaxS } } } };
	}

	void Pause::Install(Context& a_ctx)
	{
		Feature::Install(a_ctx);
		Link().OnPause([this](bool a_on, const std::string& a_reason) {
			core::log::Info("pause {} ({})", a_on ? "on" : "off", a_reason);
			Game().Freeze(a_on);
		});
	}
}
