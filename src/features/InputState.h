#pragma once
// SPDX-License-Identifier: MIT
//
// input_state: whether ULANA's input is allowed now. "Not allowed" goes out at once (a key typed in the console
// must not reach ULANA); "allowed" only once the state has been stable for 150 ms (menus flicker).

#include <optional>

#include "features/Feature.h"

namespace features
{
	class InputState final : public Feature
	{
	public:
		const char* Name() const override { return "InputState"; }
		core::json Capability() const override { return { { "input_state", true } }; }
		void OnConnected() override { _sent.reset(); }
		void Tick(core::GameClock::time_point a_now) override;

	private:
		std::optional<bool> _sent;
		bool _pendingAllowed = true;
		std::string _pendingReason;
		core::GameClock::time_point _pendingSince{};
	};
}
