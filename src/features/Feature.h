#pragma once
// SPDX-License-Identifier: MIT
//
// The shape of every feature module: one contract item each. The entry layer keeps the installed list, builds
// hello_ULANA.capabilities by merging their Capability(), and calls each hook guarded (a failing feature never
// stops the others).

#include <string>

#include "core/Clock.h"
#include "core/Log.h"
#include "core/Manifest.h"
#include "core/Roster.h"
#include "core/Settings.h"
#include "core/Texts.h"
#include "game/GameAdapter.h"
#include "link/Link.h"

namespace features
{
	struct Context
	{
		link::Link& link;
		game::GameAdapter& game;
		core::Settings& settings;
		core::Roster& roster;
		core::GameClock& clock;  // stops while the game is paused
		core::texts::Terms terms;
	};

	class Feature
	{
	public:
		virtual ~Feature() = default;
		virtual const char* Name() const = 0;
		// The part of hello_ULANA.capabilities this feature implements (null: none).
		virtual core::json Capability() const { return nullptr; }
		virtual void Install(Context& a_ctx) { _ctx = &a_ctx; }
		virtual void OnSessionStart() {}
		virtual void OnSessionEnd() {}
		virtual void OnConnected() {}
		virtual void OnDisconnected() {}
		// Per frame, after the link's Tick. a_now: steady time.
		virtual void Tick(core::GameClock::time_point a_now) { (void)a_now; }

	protected:
		Context& Ctx() { return *_ctx; }
		link::Link& Link() { return _ctx->link; }
		game::GameAdapter& Game() { return _ctx->game; }
		core::Settings& Settings() { return _ctx->settings; }
		core::Roster& Roster() { return _ctx->roster; }

	private:
		Context* _ctx = nullptr;
	};
}
