// SPDX-License-Identifier: MIT
//
// ULANA for Oblivion: the xOBSE plugin entry. Maps the game's lifecycle onto the Runtime:
//
//   xOBSE kMessage_PostLoad                every plugin loaded: hooks, adapter, features; nothing is sent
//   a game in the world (a load, a new game) SessionStart: hello_ULANA, or game_session on a running link
//                                            (after kMessage_PostLoadGame, or the first frame with a player in a
//                                            world without a session)
//   xOBSE kMessage_PreLoadGame             nothing (the load's game_session ends the conversation)
//   xOBSE kMessage_SaveGame                Saved: game_saved
//   xOBSE kMessage_ExitToMainMenu          MainMenu: goodbye_ULANA (main_menu)
//   xOBSE kMessage_ExitGame(_Console)      goodbye_ULANA (game_closing)
//   every frame (xOBSE's main loop hook)   Runtime::Tick, then the adapter's Tick

#include <shlobj.h>
#include <windows.h>

#include <filesystem>
#include <fstream>
#include <mutex>

#include "core/Log.h"
#include "features/Runtime.h"
#include "game/DialogueTopics.h"
#include "game/Engine.h"
#include "game/Hooks.h"
#include "game/ModEvents.h"
#include "game/OblivionAdapter.h"
#include "game/Voices.h"
#include "obse/PluginAPI.h"

namespace
{
	constexpr UInt32 kPluginVersion = 1;

	PluginHandle g_handle = kPluginHandle_Invalid;
	OBSEMessagingInterface* g_messaging = nullptr;
	// Never destroyed: the game closing is handled while the game still runs (goodbye_ULANA).
	game::OblivionAdapter* g_game = nullptr;
	features::Runtime* g_runtime = nullptr;
	core::GameClock g_clock;  // stops while the game is paused (lines, faces)
	bool g_inSession = false;
	bool g_sessionDue = false;
	bool g_debug = false;

	std::mutex g_logLock;
	std::ofstream g_log;
	std::ofstream g_protocol;

	// Documents/My Games/Oblivion/ULANA: the plugin's log and the protocol log, one line per message.
	std::filesystem::path LogFolder()
	{
		wchar_t docs[MAX_PATH]{};
		if (FAILED(SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, docs))) return {};
		return std::filesystem::path(docs) / L"My Games" / L"Oblivion" / L"ULANA";
	}

	void SetUpLogs()
	{
		const auto dir = LogFolder();
		if (dir.empty()) return;
		std::error_code ec;
		std::filesystem::create_directories(dir, ec);
		g_log.open(dir / L"ULANA.log", std::ios::trunc);
		g_protocol.open(dir / L"ULANA_protocol.log", std::ios::trunc);
		core::log::SetSink([](core::log::Level a_level, std::string_view a_text) {
			if (a_level == core::log::Level::kDebug && !g_debug) return;
			const char* tag = a_level == core::log::Level::kDebug ? "debug" :
			                  a_level == core::log::Level::kInfo  ? "info" :
			                  a_level == core::log::Level::kWarn  ? "warn" :
			                                                        "error";
			SYSTEMTIME t;
			GetLocalTime(&t);
			std::lock_guard lock(g_logLock);
			if (!g_log.is_open()) return;
			g_log << std::format("[{:02}:{:02}:{:02}.{:03}] [{}] {}\n", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, tag, a_text);
			g_log.flush();
		});
	}

	void StartSession()
	{
		g_sessionDue = false;
		g_inSession = true;
		g_game->SessionReset();
		g_runtime->SessionStart();
	}

	void OnFrame()
	{
		if (!g_runtime) return;
		// A loaded game (or a new one) whose world is ready: its session starts.
		if ((g_sessionDue || !g_inSession) && g_game->HostReady()) StartSession();
		g_runtime->Tick();
		g_game->SetListening(g_runtime->Link().Connected() && g_runtime->Roster().Running());
		g_game->Tick();
	}

	void Install()
	{
		if (g_runtime) return;
		if (!game::Hooks::Install()) {
			core::log::Error("ULANA is off: the frame hook could not be installed");
			return;
		}
		g_game = new game::OblivionAdapter(g_clock);
		g_runtime = new features::Runtime(*g_game, g_clock);
		g_game->Install();

		features::Runtime::Config config;
		config.mod_version = ULANA_MOD_VERSION;
		config.protocol_log = [](std::string_view a_line) {
			std::lock_guard lock(g_logLock);
			if (g_protocol.is_open()) {
				g_protocol << a_line << '\n';
				g_protocol.flush();
			}
		};
		config.on_debug_log = [](bool a_on) { g_debug = a_on; };
		std::vector<std::unique_ptr<features::Feature>> gameOnly;
		gameOnly.push_back(std::make_unique<game::DialogueTopics>());
		g_runtime->Install(std::move(config), std::move(gameOnly));
		core::log::Info("capabilities: {}", core::Dump(g_runtime->Capabilities()));
		game::Hooks::OnFrame(OnFrame);
		game::ModEvents::ListenToPlugins(g_messaging, g_handle);
	}

	void Dispatch(OBSEMessagingInterface::Message* a_msg)
	{
		switch (a_msg->type) {
		case OBSEMessagingInterface::kMessage_PostLoad:
			Install();
			break;
		case OBSEMessagingInterface::kMessage_PostLoadGame:
			// The load's success is the data pointer's value itself (non-null: loaded).
			if (g_runtime && a_msg->data != nullptr) g_sessionDue = true;
			break;
		case OBSEMessagingInterface::kMessage_SaveGame:
			if (g_runtime && g_inSession) {
				const char* path = static_cast<const char*>(a_msg->data);
				std::string name = path ? std::string(path, strnlen(path, a_msg->dataLen)) : std::string();
				name = std::filesystem::path(name).stem().string();
				g_runtime->Saved(name);
			}
			break;
		case OBSEMessagingInterface::kMessage_ExitToMainMenu:
			if (g_runtime) {
				g_inSession = false;
				g_sessionDue = false;
				g_game->Silence();
				g_runtime->MainMenu();
			}
			break;
		case OBSEMessagingInterface::kMessage_ExitGame:
		case OBSEMessagingInterface::kMessage_ExitGame_Console:
			if (g_runtime) {
				g_game->Silence();
				g_runtime->Link().Stop("game_closing");
				game::Voices::Shutdown();
			}
			break;
		default:
			break;
		}
	}

	void OnMessage(OBSEMessagingInterface::Message* a_msg)
	{
		try {
			if (a_msg) Dispatch(a_msg);
		} catch (const std::exception& e) {
			core::log::Error("xOBSE message {}: {}", a_msg ? a_msg->type : 0, e.what());
		}
	}
}

extern "C" {
__declspec(dllexport) bool OBSEPlugin_Query(const OBSEInterface* a_obse, PluginInfo* a_info)
{
	a_info->infoVersion = PluginInfo::kInfoVersion;
	a_info->name = "ULANA";
	a_info->version = kPluginVersion;
	if (a_obse->isEditor) return false;  // nothing to do in the Construction Set
	if (a_obse->oblivionVersion != OBLIVION_VERSION) return false;
	return a_obse->obseVersion >= 21;
}

__declspec(dllexport) bool OBSEPlugin_Load(const OBSEInterface* a_obse)
{
	SetUpLogs();
	core::log::Info("ULANA for Oblivion {} loading", ULANA_MOD_VERSION);
	g_handle = a_obse->GetPluginHandle();
	g_messaging = static_cast<OBSEMessagingInterface*>(a_obse->QueryInterface(kInterface_Messaging));
	auto console = static_cast<OBSEConsoleInterface*>(a_obse->QueryInterface(kInterface_Console));
	auto io = static_cast<OBSEIOInterface*>(a_obse->QueryInterface(kInterface_IO));
	if (!g_messaging || !console || !io) {
		core::log::Error("xOBSE interfaces missing (messaging {}, console {}, io {})", g_messaging != nullptr,
			console != nullptr, io != nullptr);
		return false;
	}
	game::Engine::SetInterfaces(console, io);
	auto strings = static_cast<OBSEStringVarInterface*>(a_obse->QueryInterface(kInterface_StringVar));
	if (!strings) core::log::Warn("xOBSE's string interface is missing: events from script mods are off");
	game::ModEvents::SetStringInterface(strings);
	g_messaging->RegisterListener(g_handle, "OBSE", OnMessage);
	return true;
}
}
