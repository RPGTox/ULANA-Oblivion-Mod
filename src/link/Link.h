#pragma once
// SPDX-License-Identifier: MIT
//
// The connection to ULANA: the only code that uses the ULANA SDK. Everything here, and every handler, runs on
// the thread that calls Tick() (the game's main thread). It owns ULANA's merged state (welcome /
// settings_changed) and writes every message, both ways, to the protocol log (one line each).

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "core/Log.h"
#include "link/State.h"

struct ulana_t;

namespace link
{
	// The envelope fields of a message ULANA sent.
	struct Envelope
	{
		std::string id;        // answer with Reply(..., id)
		std::string reply_to;  // the request it answers, if any
	};

	class Link
	{
	public:
		using Handler = std::function<void(const core::json& a_data, const Envelope& a_env)>;
		using ResultFn = std::function<void(const core::json& a_result)>;
		using BlockKeysFn = std::function<void(bool a_on, const std::string& a_reason, const std::vector<std::string>& a_except)>;
		using PauseFn = std::function<void(bool a_on, const std::string& a_reason)>;

		struct Config
		{
			std::string game_id;
			std::string mod_version;
			std::string session_prefix;
			core::json capabilities = core::json::object();
			std::string transport = "ws";  // "ws" or "file"
			std::string folder;            // the file bridge's transport folder
			std::function<void(std::string_view)> protocol_log;  // one line per message (may be empty)
		};

		Link() = default;
		~Link();
		Link(const Link&) = delete;
		Link& operator=(const Link&) = delete;

		// Remembers how to connect. The SDK starts at the first NewSession().
		void Start(Config a_config);
		// After a load or a new game: starts the SDK, or switches it to a new game_session.
		void NewSession();
		// Main menu, game closing: goodbye_ULANA (the SDK undoes block_keys), then idle until NewSession().
		void Stop(const char* a_reason);
		// Per frame: delivers the SDK's queued hooks on this thread.
		void Tick();

		void On(const std::string& a_type, Handler a_handler);
		// After each welcome (first connection, reconnection), once the state is merged.
		void OnConnected(std::function<void()> a_fn);
		// When the link goes down (connection lost, ULANA silent, stopped).
		void OnDisconnected(std::function<void()> a_fn);
		// After welcome / settings_changed, once the state is merged.
		void OnStateChanged(std::function<void()> a_fn);
		// ULANA's block_keys, and the SDK's own release (connection lost, max_s, stop). Only installed when the
		// capabilities declare block_keys.
		void OnBlockKeys(BlockKeysFn a_fn);
		// ULANA's pause, and the SDK's own release (connection lost, max_s, stop). Only installed when the
		// capabilities declare pause.
		void OnPause(PauseFn a_fn);

		// A command / request: sent only while connected (a stale request is worse than none). a_onResult gets
		// its result. The id, or nullopt when not sent.
		std::optional<std::string> Request(std::string_view a_type, const core::json& a_data, ResultFn a_onResult = nullptr);
		// A fact: queued by the SDK while disconnected, sent after the next welcome.
		void Fact(std::string_view a_type, const core::json& a_data);
		// Answers a ULANA request (get_target, action, request_context).
		void Reply(std::string_view a_type, core::json a_data, const std::string& a_requestId);
		// Positions (coalesced by the SDK).
		void Positions(const core::json& a_data);

		bool Connected() const { return _u && _connected; }
		bool Running() const { return _u != nullptr; }
		const std::string& Session() const { return _session; }
		const State& GetState() const { return _state; }
		// Whether ULANA wants the world context key a_key (location, time, weather), from the latest welcome /
		// settings_changed world_context: the SDK's ulana_world_context_enabled (on when none was received yet or
		// the key is not in it; on as well when the SDK is not running).
		bool WorldContextEnabled(const std::string& a_key) const;

	private:
		static void OnMessageHook(const char* a_type, const char* a_data, void* a_user);
		static void OnStateHook(int a_connected, const char* a_detail, void* a_user);
		static void OnBlockKeysHook(int a_on, const char* a_reason, const char* const* a_except, void* a_user);
		static void OnPauseHook(int a_on, const char* a_reason, void* a_user);

		void Deliver(const std::string& a_type, const core::json& a_data);
		void Disconnected();
		void StartSdk();
		const char* Send(const std::string& a_type, const core::json& a_data);
		void Log(std::string_view a_dir, std::string_view a_type, std::string_view a_id, const core::json& a_data);
		template <class F>
		void Guard(const char* a_what, F&& a_fn);

		Config _config;
		bool _configured = false;
		ulana_t* _u = nullptr;
		bool _connected = false;
		std::string _session;
		std::string _capabilitiesText;
		State _state;

		std::unordered_map<std::string, std::vector<Handler>> _handlers;
		std::vector<std::function<void()>> _onConnected;
		std::vector<std::function<void()>> _onDisconnected;
		std::vector<std::function<void()>> _onState;
		BlockKeysFn _onBlockKeys;
		PauseFn _onPause;
		std::unordered_map<std::string, ResultFn> _pending;  // request id -> its result handler
	};
}
