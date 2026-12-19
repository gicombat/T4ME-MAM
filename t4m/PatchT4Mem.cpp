// ==========================================================
// T4M project
//
// Component: clientdll
// Purpose: C++ reconstruction of the WaW memory subsystem (flat hunk, HunkUser, PMem), detoured at the
//          vanilla VAs and working on the shared vanilla globals. The flat hunk is CoD4's
//          universal/com_memory.cpp with WaW's commit / decommit flags.
// ==========================================================

#include "StdInc.h"
#include "T4.h"
#include "Hooking.h"
#include "MemoryMgr.h"
#include <safetyhook.hpp>
#include <Windows.h>
#include <stdlib.h>
#include <string.h>

using namespace T4::engine;

namespace
{
	// Vanilla commit flag: MEM_TOP_DOWN added for spans <= 0x20000 (ignored on already-reserved pages).
	inline void HunkCommit(void* base, unsigned int size)
	{
		DWORD fl = MEM_COMMIT | (size <= 0x20000 ? MEM_TOP_DOWN : 0);
		if (!VirtualAlloc(base, size, fl, PAGE_READWRITE))
			Sys_OutOfMemError(".\\universal\\com_memory.cpp", 0);
	}

	inline void HunkDecommit(void* base, unsigned int size)
	{
		VirtualFree(base, size, MEM_DECOMMIT);
	}

	inline unsigned int PageDown(unsigned char* p) { return (unsigned int)p & 0xFFFFF000u; }
	inline unsigned int PageUp(unsigned char* p)   { return ((unsigned int)p + 0xFFF) & 0xFFFFF000u; }

	// Vanilla file string passed to Sys_OutOfMemError from the PMem allocator.
	const char* const kPMemFile = "C:\\cod5\\cod\\codsrc\\src\\universal\\physicalmemory.cpp";

	// PMem region size. Vanilla 0x12C00000 (300 MB) is too small for big custom maps (Sys_OutOfMemError).
	const unsigned int kPMemSize = 0x40000000; // 1 GB, as the former immediate patch

	// Compiled GSC of one script instance. Vanilla = 1 MB, fixed: "Hunk_UserAlloc: out of memory".
	// Reserved up front, committed page by page in Hunk_UserAlloc.
	const unsigned int kScrProgramSize = 0x1000000;
}

namespace T4_Reconstructed
{
	// WaW sub_5E4220 — usercall(size@eax). Temp allocation on the HIGH side.
	// Check: hunk_high.temp + hunk_low.temp > s_hunkTotal -> Com_Error(ERR_DROP).
	extern "C" void* __cdecl Hunk_AllocateTempMemoryHigh(int size)
	{
		const int            total = *s_hunkTotal;
		unsigned char* const base  = *s_hunkData;

		unsigned int endBuf = PageDown(base + total - hunk_high->temp);

		int hi = hunk_high->temp + size;
		hi = (hi + 15) & ~0xF;
		hunk_high->temp = hi;

		if (hi + hunk_low->temp > total)
			Com_Error(ERR_DROP,
				"Hunk_AllocateTempMemoryHigh: failed on %i bytes (total %i MB, low %i MB, high %i MB)",
				size, total / 0x100000, hunk_low->temp / 0x100000, hi / 0x100000);

		unsigned char* buf = base + total - hi;
		unsigned int   pageBase = PageDown(buf);
		if (endBuf != pageBase)
			HunkCommit((void*)pageBase, endBuf - pageBase);

		return buf;
	}

	// WaW sub_5E4300 — cdecl(). Rolls the HIGH temp cursor back to permanent and
	// decommits the pages it freed.
	extern "C" void __cdecl Hunk_ClearTempMemoryHigh()
	{
		const int            total = *s_hunkTotal;
		unsigned char* const base  = *s_hunkData;

		unsigned int beginBuf = PageDown(base + total - hunk_high->temp);
		hunk_high->temp = hunk_high->permanent;
		unsigned int target = PageDown(base + total - hunk_high->permanent);
		if (target != beginBuf)
			HunkDecommit((void*)beginBuf, target - beginBuf);
	}

	// WaW sub_5E4450 — usercall(size@eax). Temp allocation on the LOW side; each
	// block carries a hunkHeader_t {magic 0x89537892, size} at buf-0x10.
	extern "C" void* __cdecl Hunk_AllocateTempMemory(int size)
	{
		unsigned char* const base = *s_hunkData;
		if (!base)
		{
			// Pre-hunk fallback (vanilla: Z_Malloc). Zero-filled like malloc+memset.
			void* p = malloc(size);
			if (p)
				memset(p, 0, size);
			return p;
		}

		const int    total   = *s_hunkTotal;
		const int    prev    = hunk_low->temp;
		unsigned int beginBuf = PageUp(base + prev);

		const int      aligned = (hunk_low->temp + 15) & ~0xF;
		unsigned char* hdr     = base + aligned;
		const int      newTemp = aligned + size + 0x10;
		hunk_low->temp = newTemp;

		if (hunk_high->temp + newTemp > total)
			Com_Error(ERR_DROP,
				"Hunk_AllocateTempMemory: failed on %i bytes (total %i MB, low %i MB, high %i MB), needs %i more hunk bytes",
				size + 0x10, total / 0x100000, newTemp / 0x100000, hunk_high->temp / 0x100000,
				hunk_high->temp + newTemp - total);

		unsigned int endBuf = PageUp(base + newTemp);
		if (endBuf != beginBuf)
			HunkCommit((void*)beginBuf, endBuf - beginBuf);

		*(unsigned int*)hdr    = 0x89537892;      // hunkHeader_t.magic
		*(int*)(hdr + 4)       = newTemp - prev;  // hunkHeader_t.size (whole block)
		return hdr + 0x10;
	}

	// WaW sub_5E4580 — usercall(buf@esi). LIFO free of a temp-low block; the magic
	// check is the corruption guard, and a mismatch is FATAL (popup via Sys_Error).
	extern "C" void __cdecl Hunk_FreeTempMemory(char* buf)
	{
		unsigned char* const base = *s_hunkData;
		if (!base)
		{
			free(buf);
			return;
		}

		unsigned int* hdr = (unsigned int*)(buf - 0x10);
		if (hdr[0] != 0x89537892)
			Com_Error(ERR_FATAL, "Hunk_FreeTempMemory: bad magic");

		hdr[0] = 0x89537893;                 // mark freed
		const int blockSize = (int)hdr[1];   // hunkHeader_t.size

		unsigned int endBuf = PageUp(base + hunk_low->temp);
		hunk_low->temp -= blockSize;
		unsigned int beginBuf = PageUp(base + hunk_low->temp);
		if (endBuf != beginBuf)
			HunkDecommit((void*)beginBuf, endBuf - beginBuf);
	}

	// ── PMem — physical-memory stack for zone data ──────────────────────────────
	// prim[0] = LOW (grows up), prim[1] = HIGH (grows down); Sys_OutOfMemError when they cross. The free path is
	// T4M::DB_FreeXZoneMemory (PatchT4Load.cpp).
	//
	// WaW sub_5F5480 (Hunk_InitMemory) — cdecl(). One-shot lazy init of the region, sized by kPMemSize.
	extern "C" void __cdecl PMem_Init()
	{
		if (*g_pmemInited)
			return;
		*g_pmemInited = 1;

		unsigned char* buf = (unsigned char*)VirtualAlloc(0, kPMemSize, MEM_COMMIT, PAGE_READWRITE);

		PhysicalMemory* mem = &*g_mem;
		memset(mem, 0, sizeof(PhysicalMemory));
		mem->buf          = buf;
		mem->name         = (char*)"main";
		mem->prim[1].pos  = kPMemSize; // HIGH cursor starts at the top
		mem->size         = kPMemSize;
	}

	// WaW sub_5F5590 — usercall(alignment@eax, size@edi, allocType@stack).
	extern "C" void* __cdecl PMem_Alloc(int alignment, int size, int allocType)
	{
		PMem_Init(); // guarded lazy init of the PMem region (our reconstruction)

		PhysicalMemoryPrim* prim = &g_mem->prim[allocType];
		const unsigned int  mask = (unsigned int)alignment - 1;

		if (allocType == 0) // LOW, grows up
		{
			unsigned int alignedPos = (prim->pos + mask) & ~mask;
			unsigned int newPos     = alignedPos + (unsigned int)size;
			int over = (int)(newPos - g_mem->prim[1].pos);
			*g_overAllocatedSize = over;
			if (over > 0)
			{
				Com_PrintError(16, "Need %i more bytes of '%s' physical ram for alloc to succeed\n",
					over, g_mem->name);
				Sys_OutOfMemError(kPMemFile, 966);
			}
			prim->pos = newPos;
			return g_mem->buf + alignedPos;
		}
		else // HIGH, grows down (allocType == 1)
		{
			unsigned int alignedPos = ((unsigned int)prim->pos - (unsigned int)size) & ~mask;
			int over = (int)(g_mem->prim[0].pos - alignedPos);
			*g_overAllocatedSize = over;
			if (over > 0)
				Sys_OutOfMemError(kPMemFile, 1000);
			prim->pos = alignedPos;
			return g_mem->buf + alignedPos;
		}
	}
}

namespace T4M
{
	// @modified — sub_5E47B0 Hunk_UserAlloc. Commits on >= instead of >: a 0-byte alloc landing on a page boundary returned
	// an uncommitted address, and sub_693830 faults writing its '\0' there. HunkUser::locked (+0x14) = committed end.
	void* __cdecl Hunk_UserAlloc(HunkUser* user, int size, int alignment)
	{
		const int alignMask = alignment - 1;
		HunkUser* cur = user->current;
		int result = (cur->pos + alignMask) & ~alignMask;
		int newPos = result + size;
		while (newPos > cur->end)
		{
			if (user->fixed)
				Com_Error(0, "Hunk_UserAlloc: out of memory");
			HunkUser* block = Hunk_UserCreate(user->maxSize, user->name, 0, user->tempMem, user->debugMem,
				user->type, (void*)T4M::GetAddress("Hunk_UserCreate"));
			user->current = block;
			cur->next = block;
			cur = block;
			result = (cur->pos + alignMask) & ~alignMask;
			newPos = result + size;
		}

		const int committed = cur->locked;
		cur->pos = newPos;
		if (newPos > committed || (newPos == committed && committed < cur->end))
		{
			const int commitSize = ((newPos + 0x1000) & 0xFFFFF000) - committed;
			const DWORD fl = MEM_COMMIT | (commitSize > 0x20000 ? 0 : MEM_TOP_DOWN);
			if (!VirtualAlloc((void*)committed, commitSize, fl, PAGE_READWRITE))
				Sys_OutOfMemError("C:\\cod5\\cod\\codsrc\\src\\universal\\com_memory.cpp", 0x187);
			cur->locked += commitSize;
		}
		return (void*)result;
	}
}

// @wrapper — usercall(size@eax) -> cdecl. Detoured over sub_5E4220.
__declspec(naked) void W_Hunk_AllocateTempMemoryHigh()
{
	__asm
	{
		push eax
		call T4_Reconstructed::Hunk_AllocateTempMemoryHigh
		add  esp, 4
		ret
	}
}

// @wrapper — usercall(size@eax) -> cdecl. Detoured over sub_5E4450.
__declspec(naked) void W_Hunk_AllocateTempMemory()
{
	__asm
	{
		push eax
		call T4_Reconstructed::Hunk_AllocateTempMemory
		add  esp, 4
		ret
	}
}

// @wrapper — usercall(buf@esi) -> cdecl. Detoured over sub_5E4580.
__declspec(naked) void W_Hunk_FreeTempMemory()
{
	__asm
	{
		push esi
		call T4_Reconstructed::Hunk_FreeTempMemory
		add  esp, 4
		ret
	}
}

// @wrapper — sub_5F5590, usercall(alignment@eax, size@edi, allocType@stack) -> cdecl; caller cleans.
__declspec(naked) void W_PMem_Alloc()
{
	__asm
	{
		mov  ecx, [esp + 4]   // allocType (caller's stack arg)
		push ecx
		push edi              // size
		push eax              // alignment
		call T4_Reconstructed::PMem_Alloc
		add  esp, 0xC
		ret
	}
}

void PatchT4_Mem()
{
	// Flat-hunk temp family. USE_JUMP: nothing returns into vanilla.
	Detours::X86::DetourFunction(T4M::GetAddress("Hunk_AllocateTempMemoryHigh"),
		(uintptr_t)&W_Hunk_AllocateTempMemoryHigh, Detours::X86Option::USE_JUMP);
	Detours::X86::DetourFunction(T4M::GetAddress("Hunk_ClearTempMemoryHigh"),
		(uintptr_t)&T4_Reconstructed::Hunk_ClearTempMemoryHigh, Detours::X86Option::USE_JUMP);
	Detours::X86::DetourFunction(T4M::GetAddress("Hunk_AllocateTempMemory"),
		(uintptr_t)&W_Hunk_AllocateTempMemory, Detours::X86Option::USE_JUMP);
	Detours::X86::DetourFunction(T4M::GetAddress("Hunk_FreeTempMemory"),
		(uintptr_t)&W_Hunk_FreeTempMemory, Detours::X86Option::USE_JUMP);

	// PMem init + alloc. The free path is in PatchT4Load.cpp.
	Detours::X86::DetourFunction(T4M::GetAddress("Hunk_InitMemory"),
		(uintptr_t)&T4_Reconstructed::PMem_Init, Detours::X86Option::USE_JUMP);
	Detours::X86::DetourFunction(T4M::GetAddress("Hunk_UserAlloc"),
		(uintptr_t)&T4M::Hunk_UserAlloc, Detours::X86Option::USE_JUMP);
	Detours::X86::DetourFunction(T4M::GetAddress("PMem_Alloc"),
		(uintptr_t)&W_PMem_Alloc, Detours::X86Option::USE_JUMP);

	// Scr_BeginLoadScripts inlines Hunk_UserCreate(1 MB, fixed).
	Memory::VP::Patch<uint32_t>(T4M::GetAddress("scr_programReserve_patch") + 1, kScrProgramSize); // push dwSize
	Memory::VP::Patch<uint32_t>(T4M::GetAddress("scr_programEnd_patch") + 2, kScrProgramSize);     // lea eax, [ebp+size]
	Memory::VP::Patch<uint32_t>(T4M::GetAddress("scr_programMaxSize_patch") + 3, kScrProgramSize); // mov [ebp+8], size

	static_assert(sizeof(scrVarPub_t) == 0x18048, "scrVarPub_t stride");
	static auto scr_program_report = safetyhook::create_mid(T4M::GetAddress("Scr_EndLoadScripts"), [](SafetyHookContext& ctx) {
		const int inst = *(int*)(ctx.esp + 4);
		const scrVarPub_t* pub = &*gScrVarPub + inst;
		if (pub->programHunkUser && pub->programBuffer)
			Com_Printf(0, "[T4M] script program (instance %d): %d KB of %d KB\n", inst,
				(pub->programHunkUser->current->pos - (int)pub->programBuffer) / 1024, (int)(kScrProgramSize / 1024));
	});
}
