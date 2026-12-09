// SPDX-License-Identifier: MIT
#include "game/Hooks.h"

#include <cstring>

#include "core/Log.h"
#include "obse_common/SafeWrite.h"

namespace game::Hooks
{
	namespace
	{
		// The frame: the engine's main loop, at the instruction just before xOBSE's own main loop hook (xOBSE writes its
		// jmp at 0x0040F19D only after loading its plugins, so it cannot be chained from a plugin). The 6 bytes here,
		// mov edx, [0x00B3F928], are moved into the plugin's stub, which then goes on at 0x0040F19D (xOBSE's hook).
		constexpr UInt32 kFrameHookAddr = 0x0040F197;
		constexpr unsigned char kFrameHookBytes[] = { 0x8B, 0x15, 0x28, 0xF9, 0xB3, 0x00 };
		constexpr UInt32 kFrameHookRetn = 0x0040F19D;
		// The engine's menu mode test (bool __cdecl IsMenuMode(void), xOBSE GameAPI). Its first instructions:
		// push 1; push 0; call InterfaceManager::GetSingleton (0x582160); then it goes on at 0x578F69.
		constexpr UInt32 kIsMenuModeAddr = 0x00578F60;
		constexpr unsigned char kIsMenuModePrologue[] = { 0x6A, 0x01, 0x6A, 0x00, 0xE8, 0xF7, 0x91, 0x00, 0x00 };
		constexpr std::size_t kPrologueSize = sizeof(kIsMenuModePrologue);
		constexpr UInt32 kGetInterfaceManagerAddr = 0x00582160;

		std::function<void()> g_onFrame;
		UInt32 g_frameRetn = kFrameHookRetn;
		bool g_frozen = false;
		bool g_canFreeze = false;
		// The original IsMenuMode: the moved prologue, then a jmp back after it.
		alignas(16) unsigned char g_trampoline[32];
		using IsMenuModeFn = bool(__cdecl*)();

		void __cdecl Frame()
		{
			// Any failure stays here: the game's frame goes on.
			try {
				if (g_onFrame) g_onFrame();
			} catch (const std::exception& e) {
				core::log::Error("frame: {}", e.what());
			} catch (...) {
				core::log::Error("frame: unknown exception");
			}
		}

		__declspec(naked) void MainLoopChain()
		{
			__asm {
				pushfd
				pushad
				call	Frame
				popad
				popfd
				mov		edx, dword ptr ds:[0x00B3F928]
				jmp		[g_frameRetn]
			}
		}

		bool __cdecl IsMenuModeDetour()
		{
			if (g_frozen) return true;
			return reinterpret_cast<IsMenuModeFn>(static_cast<void*>(g_trampoline))();
		}

		bool InstallFrame()
		{
			const auto* code = reinterpret_cast<const unsigned char*>(kFrameHookAddr);
			if (std::memcmp(code, kFrameHookBytes, sizeof(kFrameHookBytes)) != 0) {
				core::log::Error("frame hook: 0x{:08X} is not the expected code (not Oblivion 1.2.0.416, or another mod patched it)",
					kFrameHookAddr);
				return false;
			}
			WriteRelJump(kFrameHookAddr, reinterpret_cast<UInt32>(&MainLoopChain));
			SafeWrite8(kFrameHookAddr + 5, 0x90);
			FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(kFrameHookAddr), sizeof(kFrameHookBytes));
			core::log::Info("frame hook installed");
			return true;
		}

		bool InstallFreeze()
		{
			const auto* code = reinterpret_cast<const unsigned char*>(kIsMenuModeAddr);
			if (std::memcmp(code, kIsMenuModePrologue, kPrologueSize) != 0) {
				core::log::Warn("IsMenuMode at 0x{:08X} is not the expected code (another mod patched it?): ULANA's pause is off",
					kIsMenuModeAddr);
				return false;
			}
			DWORD old = 0;
			if (!VirtualProtect(g_trampoline, sizeof(g_trampoline), PAGE_EXECUTE_READWRITE, &old)) return false;
			// The two pushes as they are, the call re-aimed from the trampoline, then a jmp to the rest.
			auto rel = [](UInt32 a_from, UInt32 a_to) { return static_cast<SInt32>(a_to - (a_from + 5)); };
			const UInt32 base = reinterpret_cast<UInt32>(&g_trampoline[0]);
			std::memcpy(g_trampoline, kIsMenuModePrologue, 4);
			g_trampoline[4] = 0xE8;
			*reinterpret_cast<SInt32*>(&g_trampoline[5]) = rel(base + 4, kGetInterfaceManagerAddr);
			g_trampoline[9] = 0xE9;
			*reinterpret_cast<SInt32*>(&g_trampoline[10]) = rel(base + 9, kIsMenuModeAddr + kPrologueSize);
			FlushInstructionCache(GetCurrentProcess(), g_trampoline, sizeof(g_trampoline));
			WriteRelJump(kIsMenuModeAddr, reinterpret_cast<UInt32>(&IsMenuModeDetour));
			for (std::size_t i = 5; i < kPrologueSize; ++i) SafeWrite8(kIsMenuModeAddr + i, 0x90);
			FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(kIsMenuModeAddr), kPrologueSize);
			core::log::Info("pause hook installed");
			return true;
		}
	}

	bool Install()
	{
		static bool done = false;
		static bool ok = false;
		if (done) return ok;
		done = true;
		ok = InstallFrame();
		if (ok) g_canFreeze = InstallFreeze();
		return ok;
	}

	void OnFrame(std::function<void()> a_fn) { g_onFrame = std::move(a_fn); }

	bool CanFreeze() { return g_canFreeze; }

	void SetFrozen(bool a_on) { g_frozen = a_on && g_canFreeze; }

	bool Frozen() { return g_frozen; }

	bool MenuMode()
	{
		if (g_canFreeze) return reinterpret_cast<IsMenuModeFn>(static_cast<void*>(g_trampoline))();
		return reinterpret_cast<IsMenuModeFn>(kIsMenuModeAddr)();
	}
}
