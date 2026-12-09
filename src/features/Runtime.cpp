// SPDX-License-Identifier: MIT
#include "features/Runtime.h"

#include "features/Actions.h"
#include "features/AutoStart.h"
#include "features/Characters.h"
#include "features/Commands.h"
#include "features/Display.h"
#include "features/Events.h"
#include "features/ExternalEvents.h"
#include "features/GamePause.h"
#include "features/Pause.h"
#include "features/InputState.h"
#include "features/Membership.h"
#include "features/Notifications.h"
#include "features/Positions.h"
#include "features/RosterSync.h"
#include "features/Speech.h"
#include "features/Subtitles.h"
#include "features/Target.h"
#include "features/VanillaLines.h"
#include "features/WorldContext.h"

namespace features
{
	using core::json;

	Runtime::Runtime(game::GameAdapter& a_game, core::GameClock& a_clock) : _game(a_game), _clock(a_clock) {}

	Runtime::~Runtime() = default;

	template <class F>
	void Runtime::Each(const char* a_what, F&& a_fn)
	{
		for (auto& f : _features) {
			try {
				a_fn(*f);
			} catch (const std::exception& e) {
				// A failing feature never stops the others.
				core::log::Error("{} {}: {}", f->Name(), a_what, e.what());
			}
		}
	}

	json Runtime::Capabilities() const
	{
		json caps = json::object();
		for (const auto& f : _features) {
			const json c = f->Capability();
			if (c.is_object()) caps.update(c);
		}
		return caps;
	}

	void Runtime::Install(Config a_config, std::vector<std::unique_ptr<Feature>> a_gameOnly)
	{
		_onDebugLog = std::move(a_config.on_debug_log);
		_ctx = std::make_unique<Context>(Context{ _link, _game, _settings, _roster, _clock, {} });

		auto pause = std::make_unique<GamePause>();
		_pause = pause.get();
		auto lifecycle = std::make_unique<Lifecycle>();
		_lifecycle = lifecycle.get();
		auto world = std::make_unique<WorldContext>();
		auto characters = std::make_unique<Characters>(*world);
		auto speech = std::make_unique<Speech>();
		auto commands = std::make_unique<Commands>(*characters);
		auto* commandsPtr = commands.get();

		_features.push_back(std::move(pause));  // first: the lines' time stops while the game is paused
		_features.push_back(std::make_unique<RosterSync>());
		_features.push_back(std::move(lifecycle));
		_features.push_back(std::make_unique<Membership>());
		_features.push_back(std::make_unique<InputState>());
		_features.push_back(std::make_unique<Pause>());
		_features.push_back(std::make_unique<Positions>());
		_features.push_back(std::make_unique<Events>());
		_features.push_back(std::make_unique<Display>());
		_features.push_back(std::make_unique<Target>());
		_features.push_back(std::make_unique<Notifications>());
		_features.push_back(std::make_unique<ExternalEvents>(speech.get()));
		_features.push_back(std::make_unique<Actions>());
		_features.push_back(std::make_unique<Subtitles>(*speech));
		_features.push_back(std::make_unique<VanillaLines>());
		_features.push_back(std::move(speech));
		_features.push_back(std::move(world));
		_features.push_back(std::move(characters));
		_features.push_back(std::move(commands));
		_features.push_back(std::make_unique<AutoStart>(*commandsPtr));  // after Commands and Characters
		for (auto& f : a_gameOnly) _features.push_back(std::move(f));

		// ULANA's settings for this mod: a welcome describes them all, settings_changed what changed.
		_link.OnStateChanged([this] {
			const auto changed = _settings.Assign(_link.GetState().ModSettings());
			if (!changed.empty()) {
				std::string list;
				for (const auto& c : changed) list += (list.empty() ? "" : ", ") + c;
				core::log::Info("mod settings changed: {}", list);
			}
		});
		_settings.OnChanged([this](const std::vector<std::string>& a_changed) {
			if (_onDebugLog && std::find(a_changed.begin(), a_changed.end(), core::manifest::id::kDebugLog) != a_changed.end()) {
				_onDebugLog(_settings.Bool(core::manifest::id::kDebugLog));
			}
		});

		Each("install", [this](Feature& f) { f.Install(*_ctx); });
		_link.OnConnected([this] { Each("connected", [](Feature& f) { f.OnConnected(); }); });
		_link.OnDisconnected([this] { Each("disconnected", [](Feature& f) { f.OnDisconnected(); }); });

		link::Link::Config lc;
		lc.game_id = core::manifest::kGameId;
		lc.mod_version = a_config.mod_version;
		lc.session_prefix = core::manifest::kSessionPrefix;
		lc.capabilities = Capabilities();
		lc.transport = a_config.transport;
		lc.folder = a_config.folder;
		lc.protocol_log = std::move(a_config.protocol_log);
		_link.Start(std::move(lc));
		core::log::Info("{} features installed", _features.size());
	}

	void Runtime::EndSession()
	{
		if (!_inSession) return;
		_inSession = false;
		Each("session end", [](Feature& f) { f.OnSessionEnd(); });
	}

	void Runtime::SessionStart()
	{
		EndSession();
		_game.ForgetActors();
		_link.NewSession();
		_inSession = true;
		Each("session start", [](Feature& f) { f.OnSessionStart(); });
	}

	void Runtime::Saved(const std::string& a_saveId)
	{
		if (_lifecycle && _inSession) _lifecycle->Saved(a_saveId);
	}

	void Runtime::MainMenu()
	{
		EndSession();
		if (_lifecycle) _lifecycle->MainMenu();
	}

	void Runtime::Tick(core::GameClock::time_point a_now)
	{
		if (_pause) {
			try {
				_pause->UpdateClock(a_now);
			} catch (const std::exception& e) {
				core::log::Error("GamePause: {}", e.what());
			}
		}
		_link.Tick();
		Each("tick", [a_now](Feature& f) { f.Tick(a_now); });
	}
}
