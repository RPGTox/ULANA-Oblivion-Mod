// SPDX-License-Identifier: MIT
#include "game/Dialogue.h"

#include <algorithm>
#include <cstring>
#include <mutex>

#include "core/Facts.h"
#include "core/Log.h"
#include "game/Engine.h"
#include "obse/GameMenus.h"
#include "obse/GameObjects.h"
#include "obse_common/SafeWrite.h"

namespace game::Dialogue
{
	namespace
	{
		// ---- the engine (Oblivion 1.2.0.416) ----
		//
		// Actor::Speak (thiscall, ecx = the speaker; [esp+4] = the response's voice file path): every spoken
		// dialogue response goes through it, but not its text. First instructions: push -1; push 0x009C29C9.
		constexpr UInt32 kSpeakAddr = 0x005F7310;
		constexpr unsigned char kSpeakBytes[] = { 0x6A, 0xFF, 0x68, 0xC9, 0x29, 0x9C, 0x00 };
		// DialogueItem::GetCurrentResponse (thiscall, ecx = the item): called on the item about to be spoken just
		// before Speak, everywhere but in the dialogue menu. mov eax, [ecx+8]; test eax, eax (a je follows).
		constexpr UInt32 kCurrentResponseAddr = 0x006B7C20;
		constexpr unsigned char kCurrentResponseBytes[] = { 0x8B, 0x41, 0x08, 0x85, 0xC0 };
		// Actor::SayResponse (thiscall, ecx = the speaker, [esp+8] = the DialogueResponse, null for a refresh):
		// called by the dialogue menu only, for each line the character answers. sub esp, 0x20; push ebx; push esi.
		constexpr UInt32 kMenuLineAddr = 0x00601790;
		constexpr unsigned char kMenuLineBytes[] = { 0x83, 0xEC, 0x20, 0x53, 0x56 };
		// DialogMenu::HandleClick, right after the clicked topic's text was copied into the menu (esi = the
		// DialogMenu, its BSStringT at +0x8C). fld1; push ecx; fstp dword ptr [esp].
		constexpr UInt32 kChoiceAddr = 0x0059F042;
		constexpr unsigned char kChoiceBytes[] = { 0xD9, 0xE8, 0x51, 0xD9, 0x1C, 0x24 };
		constexpr UInt32 kTopicTextOffset = 0x8C;
		constexpr UInt32 kDialogSpeakerOffset = 0x60;  // DialogMenu::speaker (xOBSE)

		// Who called Speak: the paths whose lines are dialogue. Combat barks (0x006167BC) and raw voice files are
		// left out; the dialogue menu's lines are read at SayResponse instead (Speak returns to 0x006018F4 there).
		constexpr UInt32 kSpokenBy[] = {
			0x0062ADF9,  // HighProcess::SayTopic (Say, SayTo, greetings, idle chatter)
			0x0062ACE5,  // HighProcess::SayTopic, its other branch
			0x0062A241,  // package dialogue
			0x0062A7B7,  // package greeting
			0x00626987,  // a conversation between two characters
			0x00626A2A,  // a conversation between two characters
		};

		// HUDSubtitleMenu (menu type 0x3F2): its one subtitle line.
		constexpr UInt32 kSubtitleShowAddr = 0x005A9980;   // bool __thiscall (text, BSSoundHandle*, mode 1 = subtitle, float min)
		constexpr UInt32 kSubtitleClearAddr = 0x005A8F30;  // void __thiscall ()
		constexpr UInt32 kTileGetStringAddr = 0x00588C10;  // const char* __thiscall Tile (trait id)
		constexpr UInt32 kTraitString = 0x0FDE;
		constexpr UInt32 kSubtitleTileOffset = 0x28;
		constexpr UInt32 kSubtitleStateOffset = 0x38;   // UInt8: 2 = counting down
		constexpr UInt32 kSubtitleSecondsOffset = 0x3C; // float: seconds left
		constexpr UInt32 kSubtitleSoundOffset = 0x40;   // the voice it follows (null for ours)
		constexpr UInt8 kSubtitleCountingDown = 2;
		constexpr float kSubtitleHoldS = 60.0f;  // ULANA's Subtitles feature hides the line itself

		// DialogueResponse: BSStringT text at +0x00 (char*, UInt16 length), BSStringT voice path at +0x10.
		constexpr UInt32 kResponseVoiceOffset = 0x10;
		// DialogueItem: the current list node at +0x08 (node->data = the response).
		constexpr UInt32 kItemCurrentOffset = 0x08;

		constexpr std::size_t kMaxText = 1000;
		constexpr std::size_t kMaxQueued = 64;

		struct Raw
		{
			UInt32 speaker = 0;
			std::string text;  // cp1252
			bool menu = false;
		};

		std::mutex g_lock;
		std::vector<Raw> g_raw;
		std::string g_choice;  // the topic the player clicked, until the answer is read (cp1252)
		std::vector<std::string> g_ownTopics;  // ULANA.esp's topics as shown (cp1252)
		std::vector<Click> g_clicks;           // clicks on them (text cp1252 until drained)
		UInt32 g_quietSpeaker = 0;             // the answer this character gives next is not forwarded
		void* g_lastItem = nullptr;

		UInt32 g_speakGoOn = kSpeakAddr + sizeof(kSpeakBytes);
		UInt32 g_currentResponseGoOn = kCurrentResponseAddr + sizeof(kCurrentResponseBytes);
		UInt32 g_menuLineGoOn = kMenuLineAddr + sizeof(kMenuLineBytes);
		UInt32 g_choiceGoOn = kChoiceAddr + sizeof(kChoiceBytes);

		bool g_shown = false;      // the subtitle line holds ULANA's text
		std::string g_shownText;  // as given to the engine (cp1252)

		// ---- reading engine memory (any fault: nothing) ----

		UInt32 FormIdOf(const void* a_ref)
		{
			__try {
				return a_ref ? *reinterpret_cast<const UInt32*>(static_cast<const char*>(a_ref) + 0x0C) : 0;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return 0;
			}
		}

		// A BSStringT's characters into a_out (at most kMaxText).
		bool CopyBsString(const void* a_str, char* a_out, std::size_t a_size)
		{
			__try {
				a_out[0] = 0;
				if (!a_str) return false;
				const char* data = *static_cast<const char* const*>(a_str);
				if (!data) return false;
				std::size_t n = 0;
				while (n + 1 < a_size && data[n]) {
					a_out[n] = data[n];
					++n;
				}
				a_out[n] = 0;
				return n > 0;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				a_out[0] = 0;
				return false;
			}
		}

		// The response the last read item holds, if it is the one whose voice file Speak was given.
		const void* SpokenResponse(const char* a_voicePath)
		{
			__try {
				if (!g_lastItem || !a_voicePath) return nullptr;
				const auto node = *reinterpret_cast<void* const*>(static_cast<const char*>(g_lastItem) + kItemCurrentOffset);
				if (!node) return nullptr;
				const void* response = *static_cast<void* const*>(node);
				if (!response) return nullptr;
				const char* voice = *reinterpret_cast<const char* const*>(static_cast<const char*>(response) + kResponseVoiceOffset);
				return voice == a_voicePath ? response : nullptr;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return nullptr;
			}
		}

		void Queue(Raw a_raw)
		{
			std::lock_guard lock(g_lock);
			if (g_raw.size() < kMaxQueued) g_raw.push_back(std::move(a_raw));
		}

		// ---- the hooks' handlers ----

		void __stdcall OnSpeak(const void* a_speaker, UInt32 a_returnTo, const char* a_voicePath)
		{
			try {
				bool dialogue = false;
				for (UInt32 r : kSpokenBy) dialogue = dialogue || r == a_returnTo;
				if (!dialogue) return;
				char text[kMaxText + 1];
				if (!CopyBsString(SpokenResponse(a_voicePath), text, sizeof(text))) return;
				const UInt32 speaker = FormIdOf(a_speaker);
				if (speaker) Queue({ speaker, text, false });
			} catch (...) {
			}
		}

		const void* PointerAt(const char* a_p)
		{
			__try {
				return *reinterpret_cast<void* const*>(a_p);
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return nullptr;
			}
		}

		void __stdcall OnMenuLine(const void* a_speaker, const void* a_response)
		{
			try {
				char text[kMaxText + 1];
				if (!a_response || !CopyBsString(a_response, text, sizeof(text))) return;
				const UInt32 speaker = FormIdOf(a_speaker);
				if (!speaker) return;
				std::lock_guard lock(g_lock);
				if (g_quietSpeaker == speaker) {
					g_quietSpeaker = 0;  // the answer to one of ULANA's own topics: not the game's dialogue
					return;
				}
				if (g_raw.size() < kMaxQueued) g_raw.push_back({ speaker, text, true });
			} catch (...) {
			}
		}

		void __stdcall OnChoice(const char* a_menu)
		{
			try {
				char text[kMaxText + 1];
				if (!a_menu || !CopyBsString(a_menu + kTopicTextOffset, text, sizeof(text))) return;
				const UInt32 speaker = FormIdOf(PointerAt(a_menu + kDialogSpeakerOffset));
				std::lock_guard lock(g_lock);
				if (std::find(g_ownTopics.begin(), g_ownTopics.end(), text) != g_ownTopics.end()) {
					if (speaker && g_clicks.size() < kMaxQueued) g_clicks.push_back({ speaker, text });
					g_quietSpeaker = speaker;
					return;
				}
				g_choice = text;
			} catch (...) {
			}
		}

		__declspec(naked) void SpeakHook()
		{
			__asm {
				pushad
				push	dword ptr [esp + 0x24]  // the voice path
				push	dword ptr [esp + 0x24]  // the return address
				push	ecx                     // the speaker
				call	OnSpeak
				popad
				push	-1
				push	0x009C29C9
				jmp		[g_speakGoOn]
			}
		}

		__declspec(naked) void CurrentResponseHook()
		{
			__asm {
				mov		dword ptr [g_lastItem], ecx
				mov		eax, dword ptr [ecx + 8]
				test	eax, eax
				jmp		[g_currentResponseGoOn]
			}
		}

		__declspec(naked) void MenuLineHook()
		{
			__asm {
				pushad
				push	dword ptr [esp + 0x28]  // the response
				push	ecx                     // the speaker
				call	OnMenuLine
				popad
				sub		esp, 0x20
				push	ebx
				push	esi
				jmp		[g_menuLineGoOn]
			}
		}

		__declspec(naked) void ChoiceHook()
		{
			__asm {
				pushad
				push	esi  // the DialogMenu
				call	OnChoice
				popad
				fld1
				push	ecx
				fstp	dword ptr [esp]
				jmp		[g_choiceGoOn]
			}
		}

		bool Patch(UInt32 a_addr, const unsigned char* a_bytes, std::size_t a_size, void* a_stub, const char* a_what)
		{
			if (std::memcmp(reinterpret_cast<const void*>(a_addr), a_bytes, a_size) != 0) {
				core::log::Warn("{} hook: 0x{:08X} is not the expected code (another mod patched it?)", a_what, a_addr);
				return false;
			}
			WriteRelJump(a_addr, reinterpret_cast<UInt32>(a_stub));
			for (std::size_t i = 5; i < a_size; ++i) SafeWrite8(a_addr + i, 0x90);
			FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(a_addr), a_size);
			return true;
		}

		// ---- the subtitle line ----

		char* SubtitleMenu() { return reinterpret_cast<char*>(GetMenuByType(kMenuType_HUDSubtitle)); }

		bool ShowRaw(char* a_menu, const char* a_text)
		{
			__try {
				using Show = bool(__thiscall*)(void*, const char*, void*, UInt32, float);
				if (!reinterpret_cast<Show>(kSubtitleShowAddr)(a_menu, a_text, nullptr, 1, 0.0f)) return false;
				if (*reinterpret_cast<UInt8*>(a_menu + kSubtitleStateOffset) == kSubtitleCountingDown) {
					*reinterpret_cast<float*>(a_menu + kSubtitleSecondsOffset) = kSubtitleHoldS;
				}
				return true;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return false;
			}
		}

		// The line still shows ULANA's text (no game line replaced it).
		bool StillOurs(char* a_menu, const char* a_text)
		{
			__try {
				if (*reinterpret_cast<void**>(a_menu + kSubtitleSoundOffset) != nullptr) return false;
				void* tile = *reinterpret_cast<void**>(a_menu + kSubtitleTileOffset);
				if (!tile) return false;
				using GetString = const char*(__thiscall*)(void*, UInt32);
				const char* now = reinterpret_cast<GetString>(kTileGetStringAddr)(tile, kTraitString);
				return now && std::strcmp(now, a_text) == 0;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return false;
			}
		}

		void ClearRaw(char* a_menu)
		{
			__try {
				using Clear = void(__thiscall*)(void*);
				reinterpret_cast<Clear>(kSubtitleClearAddr)(a_menu);
			} __except (EXCEPTION_EXECUTE_HANDLER) {
			}
		}
	}

	bool Install()
	{
		// The lines need Speak and the current response together; the dialogue menu's lines and choices stand alone.
		const bool speak = Patch(kCurrentResponseAddr, kCurrentResponseBytes, sizeof(kCurrentResponseBytes), &CurrentResponseHook, "dialogue response") &&
		                   Patch(kSpeakAddr, kSpeakBytes, sizeof(kSpeakBytes), &SpeakHook, "speech");
		const bool menu = Patch(kMenuLineAddr, kMenuLineBytes, sizeof(kMenuLineBytes), &MenuLineHook, "dialogue menu line");
		const bool choice = Patch(kChoiceAddr, kChoiceBytes, sizeof(kChoiceBytes), &ChoiceHook, "dialogue choice");
		core::log::Info("dialogue hooks: spoken lines {}, dialogue menu {}, choices {}", speak ? "on" : "off", menu ? "on" : "off",
			choice ? "on" : "off");
		return speak || menu;
	}

	std::vector<Line> Drain()
	{
		std::vector<Raw> raw;
		std::string choice;
		{
			std::lock_guard lock(g_lock);
			raw.swap(g_raw);
			if (!raw.empty()) choice = g_choice;
		}
		std::vector<Line> out;
		const UInt32 player = Engine::IdOf(Engine::Player());
		bool choiceUsed = false;
		for (auto& r : raw) {
			if (r.speaker == player) continue;  // the player's own lines are their choices
			Line l;
			l.speaker = r.speaker;
			l.text = core::ToUtf8(r.text);
			if (r.menu) {
				l.listener = player;
				if (!choiceUsed && !choice.empty()) l.choice = core::ToUtf8(choice);
				choiceUsed = true;  // a multi-part answer: the choice goes with its first part
			}
			out.push_back(std::move(l));
		}
		if (choiceUsed) {
			std::lock_guard lock(g_lock);
			if (g_choice == choice) g_choice.clear();
		}
		return out;
	}

	void SetOwnTopics(const std::vector<std::string>& a_textsUtf8)
	{
		std::lock_guard lock(g_lock);
		g_ownTopics.clear();
		for (const auto& t : a_textsUtf8) {
			if (!t.empty()) g_ownTopics.push_back(Engine::ToGameText(t));
		}
	}

	std::vector<Click> DrainClicks()
	{
		std::vector<Click> out;
		{
			std::lock_guard lock(g_lock);
			out.swap(g_clicks);
		}
		for (auto& c : out) c.text = core::ToUtf8(c.text);
		return out;
	}

	void Clear()
	{
		std::lock_guard lock(g_lock);
		g_raw.clear();
		g_clicks.clear();
		g_quietSpeaker = 0;
		g_choice.clear();
		g_shown = false;
		g_shownText.clear();
	}

	void ShowSubtitle(const std::string& a_speaker, const std::string& a_text)
	{
		char* menu = SubtitleMenu();
		if (!menu || a_text.empty()) return;
		std::string text = Engine::ToGameText(a_speaker.empty() ? a_text : a_speaker + ": " + a_text);
		if (text.size() > kMaxText) text.resize(kMaxText);
		g_shown = ShowRaw(menu, text.c_str());
		g_shownText = g_shown ? text : std::string();
	}

	void HideSubtitle()
	{
		if (!g_shown) return;
		g_shown = false;
		char* menu = SubtitleMenu();
		// Only ULANA's own line is taken away, never a line the game put there since.
		if (menu && StillOurs(menu, g_shownText.c_str())) ClearRaw(menu);
		g_shownText.clear();
	}
}
