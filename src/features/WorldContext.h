#pragma once
// SPDX-License-Identifier: MIT
//
// World context (context_update without a character): the player's place, the game's clock and the sky, as the
// reserved keys location, time and weather, declared under capabilities.context.world (Characters declares the
// context object). The player switches each one on or off in ULANA's Game Mod tab (world_context); a key that is
// off is neither gathered nor sent. Sent in full at each conversation start (ULANA clears every block when a
// conversation ends), then during the conversation each key that changed: another place, another game hour,
// another weather (checked every second), or a key switched on. The request_context reply carries every key that
// is on (Characters sends it).

#include <map>
#include <optional>

#include "core/WorldContext.h"
#include "features/Feature.h"

namespace features
{
	class WorldContext final : public Feature
	{
	public:
		const char* Name() const override { return "WorldContext"; }
		void Install(Context& a_ctx) override;
		void OnSessionStart() override { _sent.reset(); }
		void OnConnected() override { _sent.reset(); }
		void Tick(core::GameClock::time_point a_now) override;

		// The blocks of the keys that are on, as they are now, remembered as sent (for the request_context reply).
		// Empty when the player is not ready.
		std::vector<core::ContextBlock> Current();

	private:
		// A key's block now, and what tells a change (the whole hour for time). nullopt when the key is off.
		struct Reading
		{
			core::ContextBlock block;
			std::string compare;
		};
		std::optional<Reading> Read(const std::string& a_key);
		void SendAll();
		void SendChanges();

		std::optional<std::map<std::string, std::string>> _sent;  // key -> compare value; nullopt: not started
		core::GameClock::time_point _next{};
	};
}
