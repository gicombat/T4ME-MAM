// MAX_PRECACHE_ENTRIES 1024 -> 4096. ScriptCompile (sub_688E70) reserves one PrecacheEntry per #include and per
// file::func occurrence, summed over every file of the recursive compile; Scr_LoadScript (sub_689C60) allocas the
// table on a 128 KB thread stack. A coop client recompiles the server GSC from CG_Init (sub_663C00) in another
// order than the host: Historical, host 892 / client 1037 (R&D memory/gsc-max-precache-entries-coop-client.md).
#include "StdInc.h"
#include "T4.h"
#include "MemoryMgr.h"

namespace
{
	constexpr uint32_t kVanillaMaxPrecacheEntries = 0x400;
	constexpr uint32_t kMaxPrecacheEntries = 4096;

	T4::engine::PrecacheEntry s_precacheEntries[T4::engine::SCRIPT_INSTANCE_MAX][kMaxPrecacheEntries];

	// usercall(file@ecx, inst@edx) -> eax ; no stack args
	__declspec(naked) void Scr_LoadScript_usercall()
	{
		__asm
		{
			push    edx
			push    ecx
			call    T4_Reconstructed::Scr_LoadScript
			add     esp, 8
			retn
		}
	}
}

// @modified — sub_689C60: entries[] in static storage, one table per instance (server / client compile on
// different threads), instead of a 0x2000 alloca.
unsigned int T4_Reconstructed::Scr_LoadScript(const char* file, T4::engine::scriptInstance_t inst)
{
	return T4::engine::Scr_LoadScriptInternal(inst, file, s_precacheEntries[inst], 0);
}

void PatchT4MAM_ScriptPrecache()
{
	const uintptr_t cap = T4M::GetAddress("ScriptCompile_maxPrecacheEntries_imm_site");
	if (!cap || *reinterpret_cast<const uint32_t*>(cap) != kVanillaMaxPrecacheEntries)
		return;     // unexpected bytes: stay vanilla (a raised cap over the 1024-entry alloca overruns the stack)

	Detours::X86::DetourFunction(T4M::GetAddress("Scr_LoadScript"),
	                             reinterpret_cast<uintptr_t>(&Scr_LoadScript_usercall),
	                             Detours::X86Option::USE_JUMP);
	Memory::VP::Patch<uint32_t>(cap, kMaxPrecacheEntries);     // cmp ecx, 400h
}
