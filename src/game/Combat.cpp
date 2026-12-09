// SPDX-License-Identifier: MIT
#include "game/Combat.h"

#include <cstring>
#include <mutex>

#include "core/Log.h"
#include "obse_common/SafeWrite.h"

namespace game::Combat
{
	namespace
	{
		// The engine's "mark an event on a reference" (cdecl: target form, the reference's ExtraDataList, event
		// mask). xOBSE hooks its first 6 bytes (push ebx; push esi; mov esi, [esp+0x10]) when a script registers an
		// event handler, and goes on at 0x004FBF96. The plugin takes the next 6 bytes: xor bl, bl; test esi, esi;
		// je 0x004FBFC2 (no branch lands inside them). There: [esp+0x0C] = target, esi = the ExtraDataList,
		// [esp+0x14] = the mask; the reference owning the list starts 0x44 bytes before it.
		constexpr UInt32 kHookAddr = 0x004FBF96;
		constexpr unsigned char kHookBytes[] = { 0x32, 0xDB, 0x85, 0xF6, 0x74, 0x26 };
		constexpr UInt32 kGoOn = 0x004FBF9C;
		constexpr UInt32 kNoList = 0x004FBFC2;
		constexpr UInt32 kExtraListOffset = 0x44;

		constexpr UInt32 kMaskDeath = 0x10;
		constexpr UInt32 kMaskHit = 0x80;
		constexpr UInt32 kMaskHitWith = 0x100;

		// The vtables of the actor classes (xOBSE's own list for 1.2.0.416).
		constexpr UInt32 kVtblPlayerCharacter = 0x00A73A0C;
		constexpr UInt32 kVtblCharacter = 0x00A6FC9C;
		constexpr UInt32 kVtblCreature = 0x00A710F4;
		constexpr UInt32 kFormIdOffset = 0x0C;

		constexpr std::size_t kMaxQueued = 512;

		std::mutex g_lock;
		std::vector<Mark> g_marks;
		UInt32 g_goOn = kGoOn;
		UInt32 g_noList = kNoList;

		// The form id of an actor, 0 when a_p is not one (an ExtraDataList need not belong to a reference).
		UInt32 ActorIdAt(const void* a_p)
		{
			if (!a_p) return 0;
			__try {
				const UInt32 vtbl = *static_cast<const UInt32*>(a_p);
				if (vtbl != kVtblPlayerCharacter && vtbl != kVtblCharacter && vtbl != kVtblCreature) return 0;
				return *reinterpret_cast<const UInt32*>(static_cast<const char*>(a_p) + kFormIdOffset);
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return 0;
			}
		}

		UInt32 FormIdAt(const void* a_p)
		{
			if (!a_p) return 0;
			__try {
				return *reinterpret_cast<const UInt32*>(static_cast<const char*>(a_p) + kFormIdOffset);
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return 0;
			}
		}

		void Queue(const Mark& a_m)
		{
			std::lock_guard lock(g_lock);
			if (g_marks.size() >= kMaxQueued) return;
			// The engine marks the same event several times in a row.
			if (!g_marks.empty()) {
				const Mark& last = g_marks.back();
				if (last.kind == a_m.kind && last.actor == a_m.actor && last.other == a_m.other) return;
			}
			g_marks.push_back(a_m);
		}

		void __stdcall OnMark(const void* a_target, const char* a_list, UInt32 a_mask)
		{
			if (!a_list || !(a_mask & (kMaskDeath | kMaskHit | kMaskHitWith))) return;
			try {
				const UInt32 actor = ActorIdAt(a_list - kExtraListOffset);
				if (!actor) return;
				if (a_mask & kMaskDeath) Queue({ Mark::Kind::kDeath, actor, ActorIdAt(a_target) });
				if (a_mask & kMaskHit) Queue({ Mark::Kind::kHit, actor, ActorIdAt(a_target) });
				if (a_mask & kMaskHitWith) {
					if (const UInt32 weapon = FormIdAt(a_target)) Queue({ Mark::Kind::kHitWith, actor, weapon });
				}
			} catch (...) {
			}
		}

		__declspec(naked) void MarkHook()
		{
			__asm {
				pushad
				push	dword ptr [esp + 0x34]  // the mask
				push	esi                     // the ExtraDataList
				push	dword ptr [esp + 0x34]  // the target
				call	OnMark
				popad
				xor		bl, bl
				test	esi, esi
				je		NoList
				jmp		[g_goOn]
			NoList:
				jmp		[g_noList]
			}
		}
	}

	bool Install()
	{
		const auto* code = reinterpret_cast<const unsigned char*>(kHookAddr);
		if (std::memcmp(code, kHookBytes, sizeof(kHookBytes)) != 0) {
			core::log::Warn("combat hook: 0x{:08X} is not the expected code (another mod patched it?): attackers and killers stay unknown",
				kHookAddr);
			return false;
		}
		WriteRelJump(kHookAddr, reinterpret_cast<UInt32>(&MarkHook));
		SafeWrite8(kHookAddr + 5, 0x90);
		FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(kHookAddr), sizeof(kHookBytes));
		core::log::Info("combat hook installed");
		return true;
	}

	std::vector<Mark> Drain()
	{
		std::vector<Mark> out;
		std::lock_guard lock(g_lock);
		out.swap(g_marks);
		return out;
	}

	void Clear()
	{
		std::lock_guard lock(g_lock);
		g_marks.clear();
	}
}
