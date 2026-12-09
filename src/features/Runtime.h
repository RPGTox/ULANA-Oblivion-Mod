#pragma once
// SPDX-License-Identifier: MIT
//
// The mod without the game: the link, ULANA's settings for this mod, the roster, the game clock and the installed
// features, driven by the game's lifecycle. The plugin entry and the scenario tests both use it.
//
//   game event                    Runtime call        on the link
//   data loaded                   Install             nothing (nothing is sent before a load)
//   save loaded / new game        SessionStart        hello_ULANA, or game_session on a running link
//   game saved                    Saved               game_saved
//   quit to the main menu         MainMenu            goodbye_ULANA (main_menu)
//   game closing                  (Lifecycle::Tick)   goodbye_ULANA (game_closing)
//   every frame                   Tick                SDK hooks delivered, features ticked

#include <memory>

#include "features/Feature.h"
#include "features/GamePause.h"
#include "features/Lifecycle.h"

namespace features
{
	class Runtime
	{
	public:
		struct Config
		{
			std::string mod_version;
			std::string transport = "ws";
			std::string folder;
			std::function<void(std::string_view)> protocol_log;
			// debug_log changed (the plugin sets its log level).
			std::function<void(bool)> on_debug_log;
		};

		// a_clock: the game clock the adapter also counts on.
		Runtime(game::GameAdapter& a_game, core::GameClock& a_clock);
		~Runtime();

		// Installs the generic features, then a_gameOnly (game-only modules), and starts the link idle.
		void Install(Config a_config, std::vector<std::unique_ptr<Feature>> a_gameOnly = {});
		void SessionStart();
		void Saved(const std::string& a_saveId);
		void MainMenu();
		void Tick(core::GameClock::time_point a_now = core::GameClock::clock::now());

		// hello_ULANA.capabilities: the installed features' parts, merged.
		core::json Capabilities() const;

		link::Link& Link() { return _link; }
		core::Settings& Settings() { return _settings; }
		core::Roster& Roster() { return _roster; }
		core::GameClock& Clock() { return _clock; }

	private:
		template <class F>
		void Each(const char* a_what, F&& a_fn);
		void EndSession();

		game::GameAdapter& _game;
		link::Link _link;
		core::Settings _settings;
		core::Roster _roster;
		core::GameClock& _clock;
		std::unique_ptr<Context> _ctx;
		std::vector<std::unique_ptr<Feature>> _features;
		GamePause* _pause = nullptr;
		Lifecycle* _lifecycle = nullptr;
		bool _inSession = false;
		std::function<void(bool)> _onDebugLog;
	};
}
