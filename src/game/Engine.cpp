// SPDX-License-Identifier: MIT
#include "game/Engine.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>

#include "core/Facts.h"
#include "core/Log.h"
#include "core/WorldContext.h"
#include "obse/GameAPI.h"
#include "obse/GameActorValues.h"
#include "obse/GameData.h"
#include "obse/GameExtraData.h"
#include "obse/GameForms.h"
#include "obse/GameMagicEffects.h"
#include "obse/GameMenus.h"
#include "obse/GameObjects.h"
#include "obse/GameOSDepend.h"
#include "obse/GameProcess.h"
#include "obse/GameRTTI.h"
#include "obse/NiAPI.h"
#include "obse/NiObjects.h"
#include "obse/PluginAPI.h"
#include "obse/Utilities.h"

namespace game::Engine
{
	namespace
	{
		OBSEConsoleInterface* g_console = nullptr;
		OBSEIOInterface* g_io = nullptr;

		TESActorBase* BaseOf(Actor* a_actor)
		{
			return a_actor ? OBLIVION_CAST(a_actor->baseForm, TESForm, TESActorBase) : nullptr;
		}

		TESNPC* NpcOf(Actor* a_actor)
		{
			return a_actor ? OBLIVION_CAST(a_actor->baseForm, TESForm, TESNPC) : nullptr;
		}

		std::string FormName(TESForm* a_form)
		{
			if (!a_form) return {};
			TESFullName* full = a_form->GetFullName();
			if (!full || !full->name.m_data || !full->name.m_dataLen) return {};
			return core::ToUtf8(std::string_view(full->name.m_data, full->name.m_dataLen));
		}

		// The "Bip01 Head" node of an actor's skeleton (depth-first; skeletons hold about a hundred nodes).
		NiAVObject* FindNode(NiAVObject* a_obj, const char* a_name, int a_depth = 0)
		{
			if (!a_obj || a_depth > 64) return nullptr;
			if (a_obj->m_pcName && _stricmp(a_obj->m_pcName, a_name) == 0) return a_obj;
			NiNode* node = OBLIVION_CAST(a_obj, NiAVObject, NiNode);
			if (!node) return nullptr;
			for (UInt16 i = 0; i < node->m_children.numObjs; ++i) {
				if (auto found = FindNode(node->m_children.data[i], a_name, a_depth + 1)) return found;
			}
			return nullptr;
		}

		// The settings list does not change once the game runs: each name is looked up once.
		SettingInfo* IniSetting(const char* a_name)
		{
			static std::map<std::string, SettingInfo*> s_found;
			if (auto it = s_found.find(a_name); it != s_found.end()) return it->second;
			IniSettingCollection* ini = IniSettingCollection::GetSingleton();
			if (!ini) return nullptr;
			SettingInfo* found = nullptr;
			for (INISettingEntry* e = &ini->settingsList; e && !found; e = e->next) {
				if (e->data && e->data->name && _stricmp(e->data->name, a_name) == 0) found = e->data;
			}
			s_found[a_name] = found;
			return found;
		}

		core::Vec3 Metres(float a_x, float a_y, float a_z)
		{
			return { a_x * kMetersPerUnit, a_y * kMetersPerUnit, a_z * kMetersPerUnit };
		}
	}

	void SetInterfaces(OBSEConsoleInterface* a_console, OBSEIOInterface* a_io)
	{
		g_console = a_console;
		g_io = a_io;
	}

	PlayerCharacter* Player() { return g_thePlayer ? *g_thePlayer : nullptr; }

	Actor* ActorById(std::uint32_t a_formId)
	{
		if (!a_formId) return nullptr;
		TESForm* form = LookupFormByID(a_formId);
		if (!form || (form->typeID != kFormType_ACHR && form->typeID != kFormType_ACRE)) return nullptr;
		return OBLIVION_CAST(form, TESForm, Actor);
	}

	std::uint32_t IdOf(const TESObjectREFR* a_ref) { return a_ref ? a_ref->refID : 0; }

	std::string Name(Actor* a_actor) { return a_actor ? FormName(a_actor->baseForm) : std::string(); }

	std::string FormNameById(std::uint32_t a_formId) { return a_formId ? FormName(LookupFormByID(a_formId)) : std::string(); }

	bool Female(Actor* a_actor)
	{
		auto base = BaseOf(a_actor);
		return base && base->actorBaseData.IsFemale();
	}

	std::string Race(Actor* a_actor)
	{
		auto npc = NpcOf(a_actor);
		return npc && npc->race.race ? FormName(npc->race.race) : std::string();
	}

	std::string VoiceRace(Actor* a_actor)
	{
		auto npc = NpcOf(a_actor);
		if (!npc || !npc->race.race) return {};
		TESRace* voice = npc->race.race->voiceRaces[Female(a_actor) ? 1 : 0];
		return FormName(voice ? voice : npc->race.race);
	}

	std::uint32_t BaseId(Actor* a_actor) { return a_actor && a_actor->baseForm ? a_actor->baseForm->refID : 0; }

	bool Essential(Actor* a_actor)
	{
		auto base = BaseOf(a_actor);
		return base && base->actorBaseData.IsEssential();
	}

	bool Creature(Actor* a_actor) { return a_actor && a_actor->baseForm && a_actor->baseForm->typeID == kFormType_Creature; }

	bool Dead(Actor* a_actor) { return a_actor && a_actor->IsDead(false); }

	bool Loaded(Actor* a_actor)
	{
		return a_actor && a_actor->niNode && a_actor->parentCell && !a_actor->IsDisabled() && !a_actor->IsDeleted();
	}

	bool InCombat(Actor* a_actor) { return a_actor && a_actor->IsInCombat(false); }

	Actor* CombatTarget(Actor* a_actor)
	{
		if (!a_actor) return nullptr;
		TESForm* t = a_actor->GetCombatTarget();
		return t ? OBLIVION_CAST(t, TESForm, Actor) : nullptr;
	}

	float Health(Actor* a_actor) { return a_actor ? a_actor->GetAV_F(kActorVal_Health) : 0.0f; }

	bool Follower(Actor* a_actor)
	{
		if (!a_actor) return false;
		for (auto f : Followers()) {
			if (f == a_actor) return true;
		}
		return false;
	}

	core::Equipment Equipped(Actor* a_actor)
	{
		core::Equipment out;
		if (!a_actor) return out;
		std::vector<TESForm*> seen;
		// xOBSE's walk of the inventory's changes: the entries marked worn (right or left hand). A form can show
		// up more than once (several stacks); each is told once.
		for (TESForm* item : a_actor->GetEquippedItems()) {
			if (!item || std::find(seen.begin(), seen.end(), item) != seen.end()) continue;
			seen.push_back(item);
			std::string name = FormName(item);
			if (name.empty()) continue;
			switch (item->typeID) {
			case kFormType_Weapon:
			case kFormType_Ammo:
				out.wielded.push_back(std::move(name));
				break;
			case kFormType_Light:
				out.held.push_back(std::move(name));
				break;
			case kFormType_Armor:
			case kFormType_Clothing:
				out.worn.push_back(std::move(name));
				break;
			default:
				break;
			}
		}
		return out;
	}

	core::Vec3 Position(TESObjectREFR* a_ref)
	{
		return a_ref ? Metres(a_ref->posX, a_ref->posY, a_ref->posZ) : core::Vec3{};
	}

	std::optional<core::Vec3> HeadPosition(Actor* a_actor)
	{
		if (!a_actor) return std::nullopt;
		if (a_actor->niNode) {
			if (auto head = FindNode(a_actor->niNode, "Bip01 Head")) {
				const auto& t = head->m_worldTranslate;
				return Metres(t.x, t.y, t.z);
			}
		}
		// No skeleton yet: about a standing person's head height above the feet.
		core::Vec3 p = Position(a_actor);
		p.z += 1.6 * (a_actor->scale > 0 ? a_actor->scale : 1.0);
		return p;
	}

	double Heading(TESObjectREFR* a_ref) { return a_ref ? a_ref->rotZ : 0.0; }

	bool SameSpace(TESObjectREFR* a_a, TESObjectREFR* a_b)
	{
		if (!a_a || !a_b || !a_a->parentCell || !a_b->parentCell) return false;
		if (a_a->parentCell == a_b->parentCell) return true;
		TESWorldSpace* wa = a_a->parentCell->worldSpace;
		return wa && wa == a_b->parentCell->worldSpace;
	}

	std::optional<core::Vec3> CameraPosition()
	{
		if (!g_worldSceneGraph || !*g_worldSceneGraph) return std::nullopt;
		auto graph = reinterpret_cast<SceneGraph*>(*g_worldSceneGraph);
		if (!graph->camera) return std::nullopt;
		const auto& t = graph->camera->m_worldTranslate;
		return Metres(t.x, t.y, t.z);
	}

	std::vector<Actor*> Followers()
	{
		std::vector<Actor*> out;
		auto player = Player();
		if (!player) return out;
		auto xData = player->baseExtraList.GetByType(kExtraData_Follower);
		auto followers = xData ? OBLIVION_CAST(xData, BSExtraData, ExtraFollower) : nullptr;
		if (!followers) return out;
		for (auto node = followers->followers; node; node = node->next) {
			if (node->character) out.push_back(node->character);
		}
		return out;
	}

	std::vector<Actor*> HighActors()
	{
		std::vector<Actor*> out;
		if (!g_actorProcessManager) return out;
		for (auto node = g_actorProcessManager->highActors.Head(); node; node = node->Next()) {
			if (node->Item()) out.push_back(node->Item());
		}
		return out;
	}

	Actor* CrosshairActor()
	{
		if (!g_HUDInfoMenu || !*g_HUDInfoMenu) return nullptr;
		TESObjectREFR* ref = (*g_HUDInfoMenu)->crosshairRef;
		if (!ref || (ref->typeID != kFormType_ACHR && ref->typeID != kFormType_ACRE)) return nullptr;
		return OBLIVION_CAST(ref, TESObjectREFR, Actor);
	}

	Actor* DialogueSpeaker()
	{
		auto menu = static_cast<DialogMenu*>(GetMenuByType(kMenuType_Dialog));
		return menu ? menu->speaker : nullptr;
	}

	std::string PlaceName()
	{
		auto player = Player();
		if (!player || !player->parentCell) return {};
		TESObjectCELL* cell = player->parentCell;
		if (!cell->worldSpace) return FormName(cell);  // an interior
		return FormName(cell->worldSpace);
	}

	double GameHour()
	{
		constexpr std::uint32_t kGameHour = 0x38;  // Oblivion.esm's GLOB GameHour
		auto* form = LookupFormByID(kGameHour);
		if (!form || form->typeID != kFormType_Global) return -1;
		return static_cast<TESGlobal*>(form)->data;
	}

	std::string WeatherText()
	{
		auto player = Player();
		if (!player || !player->parentCell || !player->parentCell->worldSpace) return {};  // indoors: no sky
		Sky* sky = Sky::GetSingleton();
		if (!sky) return {};
		// A script's override wins over the climate's weather, as on screen.
		TESWeather* w = sky->weatherOverride ? sky->weatherOverride : sky->firstWeather;
		if (!w) return {};
		return core::WeatherText(w->precipType, w->lightningFrequency, w->fogDay.farFog);
	}

	bool MainMenuOpen() { return GetMenuByType(kMenuType_Main) != nullptr; }
	bool LoadingOpen() { return GetMenuByType(kMenuType_Loading) != nullptr; }
	bool ConsoleOpen() { return IsConsoleOpen(); }
	bool DialogueOpen() { return GetMenuByType(kMenuType_Dialog) != nullptr; }
	bool Quitting() { return g_osGlobals && *g_osGlobals && (*g_osGlobals)->quitGame; }

	bool KeyDown(std::uint32_t a_scanCode) { return g_io && a_scanCode < 256 && g_io->IsKeyPressed(a_scanCode); }

	bool WindowsKeyDown(std::uint32_t a_scanCode)
	{
		if (a_scanCode == 0 || a_scanCode >= 256) return false;
		// Scan code -> virtual key with the game thread's layout (a letter's virtual key follows the layout, its
		// scan code does not). Built again when the layout changes.
		static HKL s_layout = nullptr;
		static UINT s_vk[256]{};
		const HKL layout = GetKeyboardLayout(0);
		if (layout != s_layout) {
			s_layout = layout;
			constexpr UINT kScanToVkEx = 3;  // MAPVK_VSC_TO_VK_EX: left and right modifiers apart
			for (UINT code = 1; code < 256; ++code) {
				// DirectInput marks an E0-prefixed key with the high bit (0x9D right Ctrl is E0 1D).
				const UINT scan = code & 0x80 ? (0xE000 | (code & 0x7F)) : code;
				s_vk[code] = MapVirtualKeyExW(scan, kScanToVkEx, layout);
			}
			s_vk[0x45] = VK_NUMLOCK;  // the one pair Windows maps the other way round
			s_vk[0xC5] = VK_PAUSE;
		}
		const UINT vk = s_vk[a_scanCode];
		return vk != 0 && (GetAsyncKeyState(static_cast<int>(vk)) & 0x8000) != 0;
	}

	std::string ToGameText(const std::string& a_utf8)
	{
		if (a_utf8.empty()) return {};
		const int wide = MultiByteToWideChar(CP_UTF8, 0, a_utf8.data(), static_cast<int>(a_utf8.size()), nullptr, 0);
		if (wide <= 0) return a_utf8;
		std::wstring w(static_cast<std::size_t>(wide), L'\0');
		MultiByteToWideChar(CP_UTF8, 0, a_utf8.data(), static_cast<int>(a_utf8.size()), w.data(), wide);
		const int n = WideCharToMultiByte(1252, 0, w.data(), wide, nullptr, 0, "?", nullptr);
		if (n <= 0) return a_utf8;
		std::string out(static_cast<std::size_t>(n), '\0');
		WideCharToMultiByte(1252, 0, w.data(), wide, out.data(), n, "?", nullptr);
		return out;
	}

	void Notify(const std::string& a_text)
	{
		if (!a_text.empty()) QueueUIMessage(ToGameText(a_text).c_str(), 0, 1, 4.0f);
	}

	void MessageBox(const std::string& a_text)
	{
		if (!a_text.empty()) ShowMessageBox(ToGameText(a_text).c_str(), ShowMessageBox_Callback, 0, "Ok", nullptr);
	}

	bool RunConsole(const std::string& a_line)
	{
		if (!g_console) return false;
		return g_console->RunScriptLine(a_line.c_str());
	}

	bool RunOn(TESObjectREFR* a_ref, const std::string& a_line)
	{
		if (!g_console || !a_ref) return false;
		if (g_console->version < 2 || !g_console->RunScriptLine2) return false;
		return g_console->RunScriptLine2(a_line.c_str(), a_ref, true);
	}

	bool PlayerHasSpell(std::uint32_t a_formId)
	{
		auto player = Player();
		auto npc = player && player->baseForm ? OBLIVION_CAST(player->baseForm, TESForm, TESNPC) : nullptr;
		if (!npc) return false;
		for (const TESSpellList::Entry* e = &npc->spellList.spellList; e; e = e->next) {
			if (e->type && e->type->refID == a_formId) return true;
		}
		return false;
	}

	std::uint32_t UlanaFormId(std::uint32_t a_localId)
	{
		const auto index = ModIndex("ULANA.esp");
		return index ? (static_cast<std::uint32_t>(*index) << 24) | a_localId : 0;
	}

	bool SetGlobal(std::uint32_t a_formId, float a_value)
	{
		TESForm* form = a_formId ? LookupFormByID(a_formId) : nullptr;
		auto global = form ? OBLIVION_CAST(form, TESForm, TESGlobal) : nullptr;
		if (!global) return false;
		global->data = a_value;
		return true;
	}

	std::optional<int> Disposition(Actor* a_actor, Actor* a_target)
	{
		// The GetDisposition command (0x00503990, through 0x004F4E20) calls this virtual on the actor once both are
		// actors: int __thiscall (Actor* target), vtable offset 0x224.
		constexpr std::size_t kDispositionSlot = 0x224 / sizeof(void*);
		if (!a_actor || !a_target) return std::nullopt;
		using Fn = int(__thiscall*)(Actor*, Actor*);
		auto vtbl = *reinterpret_cast<void***>(a_actor);
		return reinterpret_cast<Fn>(vtbl[kDispositionSlot])(a_actor, a_target);
	}

	float Aggression(Actor* a_actor) { return a_actor ? a_actor->GetAV_F(kActorVal_Aggression) : 0.0f; }

	std::uint32_t CurrentPackageId(Actor* a_actor)
	{
		if (!a_actor) return 0;
		TESPackage* p = a_actor->GetCurrentPackage();
		return p ? p->refID : 0;
	}

	std::optional<float> IniFloat(const char* a_name)
	{
		SettingInfo* s = IniSetting(a_name);
		if (!s || s->Type() != SettingInfo::kSetting_Float) return std::nullopt;
		return s->f;
	}

	std::optional<bool> IniBool(const char* a_name)
	{
		SettingInfo* s = IniSetting(a_name);
		if (!s || s->Type() != SettingInfo::kSetting_Bool) return std::nullopt;
		return s->b;
	}

	std::optional<std::uint8_t> ModIndex(const char* a_plugin)
	{
		if (!g_dataHandler || !*g_dataHandler) return std::nullopt;
		const UInt8 i = (*g_dataHandler)->GetModIndex(a_plugin);
		if (i == 0xFF) return std::nullopt;
		return i;
	}

	std::vector<std::pair<const void*, std::uint32_t>> PlayerEffects()
	{
		std::vector<std::pair<const void*, std::uint32_t>> out;
		auto player = Player();
		if (!player) return out;
		for (auto node = player->magicTarget.GetEffectList(); node; node = node->next) {
			ActiveEffect* e = node->data;
			if (!e || !e->item) continue;
			SpellItem* spell = OBLIVION_CAST(e->item, MagicItem, SpellItem);
			if (spell) out.emplace_back(e, spell->refID);
		}
		return out;
	}
}
