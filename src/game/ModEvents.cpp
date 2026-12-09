// SPDX-License-Identifier: MIT
#include "game/ModEvents.h"

#include <mutex>
#include <string_view>

#include "core/Facts.h"
#include "core/Log.h"
#include "game/Engine.h"
#include "game/UlanaForms.h"
#include "obse/GameAPI.h"
#include "obse/GameForms.h"
#include "obse/PluginAPI.h"

namespace game::ModEvents
{
	namespace
	{
		// ULANA.esp's events quest's script variables (tools/make_esp.py).
		enum Var : UInt32
		{
			kText = 1,       // string_var
			kSource = 2,     // string_var
			kReaction = 3,   // short: 0 context only, 1 the participants answer, 2 they answer at once
			kSend = 4,       // short: 1 = Text is ready (the plugin sets it back to 0)
			kListening = 5,  // short: set by the plugin
		};
		constexpr std::size_t kMaxText = 2000;
		constexpr std::size_t kMaxQueued = 64;

		constexpr const char* kNames[] = { "RoleplayEvent", "RoleplayEventNeedingReaction", "RoleplayEventNeedingImmediateReaction" };

		OBSEStringVarInterface* g_strings = nullptr;
		std::mutex g_lock;
		std::vector<ModEvent> g_fromPlugins;
		bool g_listening = false;
		bool g_warned = false;

		std::string Trimmed(std::string a_text)
		{
			if (a_text.size() > kMaxText) a_text.resize(kMaxText);
			const auto b = a_text.find_first_not_of(" \t\r\n");
			if (b == std::string::npos) return {};
			const auto e = a_text.find_last_not_of(" \t\r\n");
			return a_text.substr(b, e - b + 1);
		}

		void OnPluginMessage(OBSEMessagingInterface::Message* a_msg)
		{
			if (!a_msg || !a_msg->data || a_msg->dataLen == 0) return;
			const char* name = EventName(static_cast<int>(a_msg->type) - 1);
			if (!name) return;  // not one of ULANA's message types
			std::string_view text(static_cast<const char*>(a_msg->data), a_msg->dataLen);
			if (const auto nul = text.find('\0'); nul != std::string_view::npos) text = text.substr(0, nul);
			ModEvent e{ name, Trimmed(std::string(text)), a_msg->sender ? a_msg->sender : "" };
			if (e.text.empty()) return;
			std::lock_guard lock(g_lock);
			if (g_fromPlugins.size() < kMaxQueued) g_fromPlugins.push_back(std::move(e));
		}

		// The quest form stays for the whole game (its variables' list is replaced by each load).
		ScriptEventList* QuestVars()
		{
			static TESQuest* quest = nullptr;
			static bool looked = false;
			if (!looked) {
				looked = true;
				if (const std::uint32_t id = Engine::UlanaFormId(forms::kEventsQuest)) {
					TESForm* form = LookupFormByID(id);
					quest = form ? OBLIVION_CAST(form, TESForm, TESQuest) : nullptr;
				}
				if (!quest) core::log::Warn("mod events: ULANA.esp's events quest not found: script events are off");
			}
			return quest ? quest->scriptEventList : nullptr;
		}

		ScriptEventList::Var* VarOf(ScriptEventList* a_list, Var a_var) { return a_list ? a_list->GetVariable(a_var) : nullptr; }

		// A string_var holds its string's id.
		std::string StringOf(ScriptEventList::Var* a_var)
		{
			if (!a_var || !g_strings || a_var->data <= 0) return {};
			const char* s = g_strings->GetString(static_cast<UInt32>(a_var->data));
			return s ? core::ToUtf8(s) : std::string();
		}

		void ClearString(ScriptEventList::Var* a_var)
		{
			if (a_var && g_strings && a_var->data > 0 && g_strings->GetString(static_cast<UInt32>(a_var->data))) {
				g_strings->SetString(static_cast<UInt32>(a_var->data), "");
			}
		}

		void ReadQuest(std::vector<ModEvent>& a_out)
		{
			ScriptEventList* vars = QuestVars();
			if (!vars) return;
			if (auto l = VarOf(vars, kListening)) l->data = g_listening ? 1.0 : 0.0;
			auto send = VarOf(vars, kSend);
			if (!send || send->data == 0) return;
			send->data = 0;
			auto text = VarOf(vars, kText);
			auto source = VarOf(vars, kSource);
			auto reaction = VarOf(vars, kReaction);
			if (!g_strings) {
				if (!g_warned) core::log::Warn("mod events: xOBSE's string interface is missing: script events are ignored");
				g_warned = true;
				return;
			}
			ModEvent e;
			const int r = reaction ? static_cast<int>(reaction->data) : 0;
			e.name = EventName(r) ? EventName(r) : kNames[0];
			e.text = Trimmed(StringOf(text));
			e.source = Trimmed(StringOf(source));
			ClearString(text);
			if (reaction) reaction->data = 0;
			if (!e.text.empty()) a_out.push_back(std::move(e));
		}
	}

	const char* EventName(int a_reaction)
	{
		if (a_reaction < 0 || a_reaction >= static_cast<int>(std::size(kNames))) return nullptr;
		return kNames[a_reaction];
	}

	void SetStringInterface(OBSEStringVarInterface* a_strings) { g_strings = a_strings; }

	void ListenToPlugins(OBSEMessagingInterface* a_messaging, std::uint32_t a_handle)
	{
		if (!a_messaging) return;
		if (a_messaging->RegisterListener(a_handle, nullptr, OnPluginMessage)) {
			core::log::Info("mod events: listening to other xOBSE plugins");
		}
	}

	std::vector<ModEvent> Drain()
	{
		std::vector<ModEvent> out;
		{
			std::lock_guard lock(g_lock);
			out.swap(g_fromPlugins);
		}
		ReadQuest(out);
		return out;
	}

	void SetListening(bool a_on) { g_listening = a_on; }

	void Clear()
	{
		std::lock_guard lock(g_lock);
		g_fromPlugins.clear();
	}
}
