// SPDX-License-Identifier: MIT
#include "link/Link.h"

#include "core/Messages.h"
#include "core/Session.h"

#include "ulana.h"

namespace link
{
	using core::json;
	namespace log = core::log;

	namespace
	{
		json Parse(const char* a_json)
		{
			if (!a_json) return json::object();
			auto j = json::parse(a_json, nullptr, false);
			return j.is_object() ? j : json::object();
		}
	}

	Link::~Link()
	{
		if (_u) {
			ulana_stop(_u, "stopped");
			_u = nullptr;
		}
	}

	template <class F>
	void Link::Guard(const char* a_what, F&& a_fn)
	{
		try {
			a_fn();
		} catch (const std::exception& e) {
			// One failing handler never stops the others, nor the game.
			log::Error("{} handler failed: {}", a_what, e.what());
		} catch (...) {
			log::Error("{} handler failed", a_what);
		}
	}

	void Link::Log(std::string_view a_dir, std::string_view a_type, std::string_view a_id, const json& a_data)
	{
		if (_config.protocol_log) {
			_config.protocol_log(std::format("{} {} {} {} {}", a_dir, _session, a_type, a_id.empty() ? "-" : a_id, core::Dump(a_data)));
		}
	}

	void Link::Start(Config a_config)
	{
		_config = std::move(a_config);
		_capabilitiesText = core::Dump(_config.capabilities);
		_configured = true;
	}

	void Link::StartSdk()
	{
		ulana_config cfg{};
		cfg.game_id = _config.game_id.c_str();
		cfg.mod_version = _config.mod_version.c_str();
		cfg.game_session = _session.c_str();
		cfg.transport = _config.transport.c_str();
		cfg.bridge_folder = _config.folder.empty() ? nullptr : _config.folder.c_str();
		cfg.capabilities_json = _capabilitiesText.c_str();
		cfg.on_pause = _config.capabilities.contains("pause") && _onPause ? OnPauseHook : nullptr;
		cfg.on_block_keys = _config.capabilities.contains("block_keys") && _onBlockKeys ? OnBlockKeysHook : nullptr;
		cfg.on_message = OnMessageHook;
		cfg.on_state = OnStateHook;
		cfg.user = this;
		_u = ulana_start(&cfg);
		if (!_u) {
			log::Error("ulana_start refused the configuration (transport {}, capabilities {})", _config.transport, _capabilitiesText);
			return;
		}
		log::Info("ULANA link started, session {}, capabilities {}", _session, _capabilitiesText);
		Log("->", "hello_ULANA", "", json{ { "game_session", _session }, { "capabilities", _config.capabilities } });
	}

	void Link::NewSession()
	{
		if (!_configured) return;
		_session = core::NewSessionId(_config.session_prefix);
		_pending.clear();
		if (!_u) {
			StartSdk();
			return;
		}
		// Same connection, new session: the SDK switches its ids, ULANA drops the old session's state.
		Send("game_session", core::msg::GameSession(_session, _config.capabilities.value("reports_saves", false)));
		log::Info("new game session {}", _session);
	}

	void Link::Stop(const char* a_reason)
	{
		if (!_u) return;
		const std::string reason = a_reason ? a_reason : "";
		log::Info("ULANA link stopping ({})", reason);
		Log("->", "goodbye_ULANA", "", json{ { "reason", reason } });
		ulana_t* u = _u;
		_u = nullptr;
		ulana_stop(u, a_reason);  // goodbye_ULANA; the SDK undoes block_keys through the hook
		const bool was = _connected;
		_connected = false;
		_pending.clear();
		if (was) Disconnected();
	}

	void Link::Tick()
	{
		if (_u) ulana_poll(_u);
	}

	void Link::On(const std::string& a_type, Handler a_handler) { _handlers[a_type].push_back(std::move(a_handler)); }
	void Link::OnConnected(std::function<void()> a_fn) { _onConnected.push_back(std::move(a_fn)); }
	void Link::OnDisconnected(std::function<void()> a_fn) { _onDisconnected.push_back(std::move(a_fn)); }
	bool Link::WorldContextEnabled(const std::string& a_key) const
	{
		return !_u || ulana_world_context_enabled(_u, a_key.c_str()) != 0;
	}

	void Link::OnStateChanged(std::function<void()> a_fn) { _onState.push_back(std::move(a_fn)); }
	void Link::OnBlockKeys(BlockKeysFn a_fn) { _onBlockKeys = std::move(a_fn); }
	void Link::OnPause(PauseFn a_fn) { _onPause = std::move(a_fn); }

	const char* Link::Send(const std::string& a_type, const json& a_data)
	{
		const char* id = ulana_send(_u, a_type.c_str(), core::Dump(a_data).c_str());
		if (!id) {
			log::Error("the SDK refused {} {}", a_type, core::Dump(a_data));
			return nullptr;
		}
		Log("->", a_type, id, a_data);
		return id;
	}

	std::optional<std::string> Link::Request(std::string_view a_type, const json& a_data, ResultFn a_onResult)
	{
		if (!Connected()) return std::nullopt;
		const char* id = Send(std::string(a_type), a_data);
		if (!id) return std::nullopt;
		std::string sid = id;  // the SDK's buffer is reused by the next call
		if (a_onResult) _pending[sid] = std::move(a_onResult);
		return sid;
	}

	void Link::Fact(std::string_view a_type, const json& a_data)
	{
		if (!_u) return;
		Send(std::string(a_type), a_data);
	}

	void Link::Reply(std::string_view a_type, json a_data, const std::string& a_requestId)
	{
		if (!Connected() || a_requestId.empty()) return;
		a_data["reply_to"] = a_requestId;
		Send(std::string(a_type), a_data);
	}

	void Link::Positions(const json& a_data)
	{
		if (!Connected()) return;
		ulana_positions(_u, core::Dump(a_data).c_str());
		Log("->", "positions", "", a_data);
	}

	void Link::OnMessageHook(const char* a_type, const char* a_data, void* a_user)
	{
		auto self = static_cast<Link*>(a_user);
		if (!self || !a_type) return;
		const std::string type = a_type;
		json data = Parse(a_data);
		self->Log("<-", type, data.value("id", ""), data);
		self->Guard(a_type, [&] { self->Deliver(type, data); });
	}

	void Link::Deliver(const std::string& a_type, const json& a_data)
	{
		Envelope env{ a_data.value("id", ""), a_data.value("reply_to", "") };
		if (a_type == "welcome") {
			_state.Welcome(a_data);
			log::Info("welcome from ULANA {}", _state.UlanaVersion());
		} else if (a_type == "settings_changed") {
			_state.Changed(a_data);
		} else if (a_type == "refused") {
			log::Warn("ULANA refused the connection: {} {}", a_data.value("reason", ""), a_data.value("detail", ""));
		} else if (a_type == "result") {
			if (auto it = _pending.find(env.reply_to); it != _pending.end()) {
				auto fn = std::move(it->second);
				_pending.erase(it);
				if (fn) Guard("result", [&] { fn(a_data); });
			}
		}
		if (auto it = _handlers.find(a_type); it != _handlers.end()) {
			for (auto& h : it->second) {
				if (h) Guard(a_type.c_str(), [&] { h(a_data, env); });
			}
		} else if (a_type != "result" && a_type != "welcome" && a_type != "settings_changed" && a_type != "refused") {
			log::Debug("{} ignored (not handled by this mod)", a_type);
		}
		if (a_type == "welcome" || a_type == "settings_changed") {
			for (auto& f : _onState) Guard("state", f);
		}
		if (a_type == "welcome") {
			for (auto& f : _onConnected) Guard("connected", f);
		}
	}

	void Link::Disconnected()
	{
		for (auto& f : _onDisconnected) Guard("disconnected", f);
	}

	void Link::OnStateHook(int a_connected, const char* a_detail, void* a_user)
	{
		auto self = static_cast<Link*>(a_user);
		if (!self) return;
		const bool was = self->_connected;
		self->_connected = a_connected != 0;
		// The SDK reports changes only, so this does not repeat while ULANA is not running.
		log::Info("link: {} ({})", self->_connected ? "connected" : "not connected", a_detail ? a_detail : "");
		if (was && !self->_connected) {
			self->_pending.clear();
			self->Disconnected();
		}
	}

	void Link::OnBlockKeysHook(int a_on, const char* a_reason, const char* const* a_except, void* a_user)
	{
		auto self = static_cast<Link*>(a_user);
		if (!self || !self->_onBlockKeys) return;
		std::vector<std::string> except;
		for (auto p = a_except; p && *p; ++p) except.emplace_back(*p);
		const std::string reason = a_reason ? a_reason : "";
		self->Log("<-", "block_keys", "", json{ { "on", a_on != 0 }, { "reason", reason }, { "except", except } });
		self->Guard("block_keys", [&] { self->_onBlockKeys(a_on != 0, reason, except); });
	}

	void Link::OnPauseHook(int a_on, const char* a_reason, void* a_user)
	{
		auto self = static_cast<Link*>(a_user);
		if (!self || !self->_onPause) return;
		const std::string reason = a_reason ? a_reason : "";
		self->Log("<-", "pause", "", json{ { "on", a_on != 0 }, { "reason", reason } });
		self->Guard("pause", [&] { self->_onPause(a_on != 0, reason); });
	}
}
