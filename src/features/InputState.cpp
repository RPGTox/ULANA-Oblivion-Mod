// SPDX-License-Identifier: MIT
#include "features/InputState.h"

#include "core/Messages.h"

namespace features
{
	void InputState::Tick(core::GameClock::time_point a_now)
	{
		if (!Link().Connected()) return;
		const std::string reason = Game().InputBlocker();
		const bool allowed = reason.empty();
		if (allowed != _pendingAllowed || reason != _pendingReason) {
			_pendingAllowed = allowed;
			_pendingReason = reason;
			_pendingSince = a_now;
			if (allowed) return;  // "allowed" waits until stable
		}
		using namespace std::chrono_literals;
		if ((allowed && a_now - _pendingSince < 150ms) || (_sent && *_sent == allowed)) return;
		_sent = allowed;
		Link().Request("input_state", core::msg::InputState(allowed, reason));
	}
}
