// ==========================================================
// T4M project
//
// Component: clientdll
// Purpose: Increasing memory pool sizes
//
// Initial author: TheApadayo
//
// Started: 2015-07-18
// ==========================================================

#include "StdInc.h"
#include <safetyhook.hpp>

#define NEW_ASSET_ENTRY_POOL_SIZE 65535
#define NEW_SORTED_MATERIALS_SIZE 8192   // >= ASSET_TYPE_MATERIAL pool size (4096)
#define NEW_MAX_GENTITIES   2048
#define ENTITY_SIZE         0x378        // 888 bytes per gentity_s
#define OLD_ENTITY_BASE     T4M::GetAddress("g_entities")
#define GSPAWN_CMP_IMM      T4M::GetAddress("GSpawn_cmp_patch")   // immediate of "cmp ecx, 3FEh" in G_Spawn
#define ENTITY_BASE_DWORD   T4M::GetAddress("g_entityBasePtr")  // dword_18F5D8C: runtime entity-base ptr
#define NEW_MAX_LOCALIZED   4096

// G_Entity pool expansion, hooked at 0x62B969 (after "call sub_5AA5F0" in sub_62B7C0, every map start), once sub_502020
// has set dword_18F5D8C to the 1024-entry BSS array 0x176C6F0.
// First time: allocate 2048 entries, copy the BSS state, rewrite the .text references. Every time: redirect
// dword_18F5D8C to the new array.
namespace T4M
{
	static BYTE* g_newEntityPool = nullptr;

	static void SetupEntityPool()
	{
		// Allocate 2048-entry entity array (2048 * 0x378 = ~1.7 MB)
		g_newEntityPool = (BYTE*)VirtualAlloc(
			NULL,
			(SIZE_T)NEW_MAX_GENTITIES * ENTITY_SIZE,
			MEM_COMMIT | MEM_RESERVE,
			PAGE_READWRITE);

		if (!g_newEntityPool) {
			T4::engine::Com_Printf(0, "^1[T4M] FATAL: entity pool VirtualAlloc failed\n");
			return;
		}

		// Copy initialized state from old 1024-entry BSS array
		memcpy(g_newEntityPool, (void*)OLD_ENTITY_BASE, 1024 * ENTITY_SIZE);

		DWORD newBase = (DWORD)g_newEntityPool;
		// "one past last entity" — upper bound for entity iteration and init loops
		DWORD newEnd  = newBase + (DWORD)NEW_MAX_GENTITIES * ENTITY_SIZE;

		// All .text references in one VirtualProtect call, byte-granular scan:
		//   0x0176C6F0 (OLD_ENTITY_BASE)         → newBase
		//   0x0184A6F0 (array end, sub_62B7C0)   → newEnd
		//   0x0184A780 (init loop, sub_502020)   → newEnd
		const DWORD TEXT_START = 0x00401000U;
		const DWORD TEXT_END   = 0x00800000U;
		DWORD oldProt;
		VirtualProtect((LPVOID)TEXT_START, TEXT_END - TEXT_START,
					   PAGE_EXECUTE_READWRITE, &oldProt);

		int patched = 0;
		for (BYTE* bp = (BYTE*)TEXT_START; bp < (BYTE*)(TEXT_END - 3); ++bp) {
			DWORD v = *(DWORD*)bp;
			if (v == OLD_ENTITY_BASE) {
				*(DWORD*)bp = newBase;  ++patched;
			} else if (v == T4M::GetAddress("entityArray_end") || v == T4M::GetAddress("entityInit_loopBound")) {
				*(DWORD*)bp = newEnd;   ++patched;
			}
		}

		VirtualProtect((LPVOID)TEXT_START, TEXT_END - TEXT_START,
					   PAGE_EXECUTE_READ, &oldProt);

		T4::engine::Com_Printf(0, "[T4M] Entity pool: base=0x%08X, %d refs patched\n",
				   newBase, patched);
	}

	static SafetyHookMid GEntityPool_hook;

	static void PatchT4_GEntityPool()
	{
		// Hook at 0x62B969: first instruction after "call sub_5AA5F0; add esp, 0Ch"
		// in sub_62B7C0 (sub_62B7C0+1A1 calls sub_5AA5F0, +1A6 is add esp; +1A9 is here).
		GEntityPool_hook = safetyhook::create_mid(T4M::GetAddress("GEntityPool_hook"), [](SafetyHookContext&) {
			if (!g_newEntityPool) {
				SetupEntityPool(); // allocate + patch .text (one-shot)
			}
			// Always restore dword_18F5D8C — sub_502020 resets it to 0x176C6F0 each map load.
			if (g_newEntityPool) {
				*(DWORD*)ENTITY_BASE_DWORD = (DWORD)g_newEntityPool;
			}
		});
	}

	// Relocation verifier — @new. Counts each pre-relocation value in .text before and after patching: the count must drop
	// by exactly the number of sites rewritten. A delta, not zero: some references legitimately stay (0x6D69EB).
	struct RelocCheck
	{
		const char* label;
		DWORD       oldValue;
		int         expectedSites;   // immediates PatchT4_MemoryLimits rewrites
		int         expectedBefore;  // occurrences in a pristine .text, counted on the exe
		int         before;
		int         after;
	};

	static RelocCheck g_relocChecks[4];
	static bool       g_relocScanned = false;

	// Real .text bounds from the PE headers — the old hardcoded 0x401000-0x800000
	// overruns into .rdata (.text actually ends at 0x7EB000).
	static void GetTextSection(BYTE** start, size_t* size)
	{
		*start = nullptr; *size = 0;
		BYTE* base = (BYTE*)GetModuleHandleA(nullptr);
		IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*)base;
		IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
		IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
		for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
			if (memcmp(sec[i].Name, ".text", 5) == 0) {
				*start = base + sec[i].VirtualAddress;
				*size  = sec[i].Misc.VirtualSize;
				return;
			}
		}
	}

	// One pass over .text for all four values at once — this runs twice during
	// init, and .text is ~4 MB.
	static void CountInText(int* counts)
	{
		for (int i = 0; i < 4; ++i)
			counts[i] = -1;

		BYTE* start; size_t size;
		GetTextSection(&start, &size);
		if (!start || size < 4)
			return;

		int n[4] = { 0, 0, 0, 0 };
		const DWORD v0 = g_relocChecks[0].oldValue, v1 = g_relocChecks[1].oldValue;
		const DWORD v2 = g_relocChecks[2].oldValue, v3 = g_relocChecks[3].oldValue;

		for (BYTE* p = start; p <= start + size - 4; ++p) {
			const DWORD v = *(DWORD*)p;
			if (v == v0) ++n[0];
			else if (v == v1) ++n[1];
			else if (v == v2) ++n[2];
			else if (v == v3) ++n[3];
		}

		for (int i = 0; i < 4; ++i)
			counts[i] = n[i];
	}

	static void RelocScanBefore()
	{
		const DWORD pool = (DWORD)T4M::GetAddress("g_assetEntryPool");
		const DWORD rgp  = (DWORD)T4M::GetAddress("rgp");

		// expectedBefore = count in a pristine .text, or a right delta on an already modified .text would pass.
		g_relocChecks[0] = { "g_assetEntryPool",            pool,             22, 22, 0, 0 };
		g_relocChecks[1] = { "g_assetEntryPool[1]",         pool + 0x10,       2,  2, 0, 0 };
		g_relocChecks[2] = { "g_assetEntryPool free-list terminator", pool + 0x7FFF0, 1, 1, 0, 0 };
		// 12 = the 11 we rewrite + the 0x6D69EB memset we deliberately leave alone.
		g_relocChecks[3] = { "rgp.sortedMaterials",         rgp,              11, 12, 0, 0 };

		int counts[4];
		CountInText(counts);
		for (int i = 0; i < 4; ++i)
			g_relocChecks[i].before = counts[i];
	}

	// Init-safe: no Com_Printf here (PatchT4_* runs before the console exists).
	static void RelocScanAfter()
	{
		int counts[4];
		CountInText(counts);
		for (int i = 0; i < 4; ++i)
			g_relocChecks[i].after = counts[i];
		g_relocScanned = true;

		for (const RelocCheck& c : g_relocChecks) {
			if (c.before < 0 || c.before - c.after == c.expectedSites)
				continue;
			char msg[256];
			_snprintf_s(msg, sizeof(msg), _TRUNCATE,
				"[T4M reloc] %s (0x%08X): expected %d sites, %d disappeared (%d -> %d)\n",
				c.label, c.oldValue, c.expectedSites, c.before - c.after, c.before, c.after);
			OutputDebugStringA(msg);
		}
	}

	// Relocated rgp.sortedMaterials — owned by PatchT4_MemoryLimits, cleared by
	// the R_InitGlobalStructs reconstruction below.
	static DWORD* g_sortedMaterials = nullptr;

	// Highest rgp.materialCount seen, sampled at the per-map material reset (sub_6E9D10, 0x6E9D3A), the last moment the
	// outgoing map's count is readable. Not in R_InitGlobalStructs, which does not run per map.
	static DWORD g_materialCountPeak = 0;

	// rgp + 0x2004 (dword_3BF3884). Derived, so it follows the `rgp` CSV key.
	static const DWORD kRgpMaterialCountOffset = 0x2004;

	static DWORD CurrentMaterialCount()
	{
		return *(DWORD*)((BYTE*)T4::engine::rgp + kRgpMaterialCountOffset);
	}

	// `validateassetpool`: walks the XAssetEntry free list (node outside the pool, misaligned, or endless list).
	void ValidateAssetEntryPool()
	{
		XAssetEntryPoolEntry* pool = T4::engine::g_assetEntryPool;
		const size_t capacity = NEW_ASSET_ENTRY_POOL_SIZE + 1;
		XAssetEntryPoolEntry* poolEnd = pool + capacity;

		XAssetEntryPoolEntry* node = *T4::engine::g_freeAssetEntries;
		size_t   count      = 0;
		int      outOfPool  = 0;
		int      misaligned = 0;
		bool     looped     = false;
		// An empty list is valid: the pool is exhausted, not corrupted.
		bool     terminated = (node == nullptr);

		// Bounded by capacity: a cycle cannot produce more steps than nodes.
		while (node)
		{
			if (node < pool || node >= poolEnd) { ++outOfPool; break; }
			if (((BYTE*)node - (BYTE*)pool) % sizeof(XAssetEntryPoolEntry)) { ++misaligned; break; }
			if (++count > capacity) { looped = true; break; }
			node = node->next;
			if (!node) terminated = true;
		}

		T4::engine::Com_Printf(0, "[T4M] asset entry pool 0x%08X, %u entries of 0x%X\n",
			(DWORD)pool, (unsigned)capacity, (unsigned)sizeof(XAssetEntryPoolEntry));

		if (terminated && count == 0)
			T4::engine::Com_Printf(0, "^3  free list: empty — the pool is exhausted\n");
		else
			T4::engine::Com_Printf(0, "  free list: %u nodes, %s\n", (unsigned)count,
				terminated ? "^2terminated^7" : "^1NOT terminated^7");

		if (outOfPool)
			T4::engine::Com_Printf(0, "^1  node outside the pool after %u steps\n", (unsigned)count);
		if (misaligned)
			T4::engine::Com_Printf(0, "^1  misaligned node after %u steps\n", (unsigned)count);
		if (looped)
			T4::engine::Com_Printf(0, "^1  walk exceeded pool capacity — the list loops\n");
	}

	// `listassetcaps`: requested pool size vs reachable cap. Only types with a known tighter limit carry a note.
	void ListAssetCaps()
	{
		// effective == 0 means "known to be lower than requested, exact value
		// not established" — do not guess one here.
		struct KnownCap { int type; unsigned effective; const char* cause; };
		static const KnownCap knownCaps[] = {
			{ T4::engine::ASSET_TYPE_MATERIAL, 2048,
			  "Material_SetSortedIndex (sub_6E9900) packs the index in 11 bits" },
			{ T4::engine::ASSET_TYPE_WEAPON, 0,
			  "pool expansion paused; the binding limit is the weapon arrays, not this pool" },
		};

		// "elem size" = DB_GetXAssetTypeSize(type), i.e. sizeof the asset struct
		// (this is where the patched 0x9DC weapon stride shows up).
		T4::engine::Com_Printf(0, "%-24s %8s %9s %11s  %s\n",
			"asset type", "entries", "elem size", "pool bytes", "effective cap");

		for (int type = 0; type < T4::engine::ASSET_TYPE_MAX; ++type)
		{
			const unsigned requested = T4::engine::g_poolSize[type];
			if (!requested)
				continue;

			const int elemSize = T4M::DB_GetXAssetTypeSize(type);
			const KnownCap* cap = nullptr;
			for (const KnownCap& k : knownCaps)
				if (k.type == type) { cap = &k; break; }

			T4::engine::Com_Printf(0, "%-24s %8u %9d %11u  ",
				T4M::DB_GetXAssetTypeName(type), requested, elemSize,
				requested * (unsigned)elemSize);

			if (cap && cap->effective == 0)
				T4::engine::Com_Printf(0, "^3unknown^7 — %s\n", cap->cause);
			else if (cap && cap->effective < requested)
				T4::engine::Com_Printf(0, "^3%u^7 — %s\n", cap->effective, cap->cause);
			else
				T4::engine::Com_Printf(0, "^2%u^7\n", requested);
		}

		T4::engine::Com_Printf(0, "shared XAssetEntry pool: %u entries\n",
			(unsigned)NEW_ASSET_ENTRY_POOL_SIZE);

		// live = the loaded map, peak = highest since startup. The live count is folded in first: on the first map the peak
		// hook has not fired yet.
		const DWORD live = T4M::CurrentMaterialCount();
		if (live > T4M::g_materialCountPeak)
			T4M::g_materialCountPeak = live;
		const DWORD peak = T4M::g_materialCountPeak;

		T4::engine::Com_Printf(0, "rgp.materialCount: live %u, peak %u, addressable %u\n",
			live, peak, 2048u);
		T4::engine::Com_Printf(0,
			"  (materials registered with the renderer, one sorted index each --\n"
			"   NOT the same population as `listassetcounts`, which counts pool\n"
			"   entries and counts an overridden name once per version)\n");

		const DWORD high = peak;
		if (high > 2048)
			T4::engine::Com_Printf(0,
				"^1  OVER THE 11-BIT INDEX CEILING by %u — sorted indices wrap silently\n", high - 2048);
		else if (high > 1843)   // 90%
			T4::engine::Com_Printf(0, "^3  within 10%% of the ceiling\n");
		else
			T4::engine::Com_Printf(0, "^2  clear of the ceiling\n");
	}

	// Console command backing (`verifyrelocs`) — runtime, console is up here.
	void VerifyRelocations()
	{
		if (!g_relocScanned) {
			T4::engine::Com_Printf(0, "^3[T4M] relocation scan never ran\n");
			return;
		}

		BYTE* start; size_t size;
		GetTextSection(&start, &size);
		T4::engine::Com_Printf(0, "[T4M] relocation check (.text 0x%08X + 0x%X)\n", (DWORD)start, (DWORD)size);

		for (const RelocCheck& c : g_relocChecks) {
			const int gone = c.before - c.after;
			const bool ok  = (gone == c.expectedSites) && (c.before == c.expectedBefore);
			T4::engine::Com_Printf(0, "%s  %-40s 0x%08X  %2d/%2d rewritten, %d left\n",
				ok ? "^2 OK ^7" : "^1FAIL^7", c.label, c.oldValue, gone, c.expectedSites, c.after);
			if (c.before != c.expectedBefore)
				T4::engine::Com_Printf(0,
					"^1      baseline %d, expected %d — .text was already modified before the scan\n",
					c.before, c.expectedBefore);
		}
	}
}
// @modified — sub_6D69D0 R_InitGlobalStructs, plus the sortedMaterials clear. DETOURED — do not call directly.
void T4_Reconstructed::R_InitGlobalStructs()
{
	BYTE* rg  = T4::engine::rg;
	BYTE* rgp = T4::engine::rgp;

	T4::engine::Mem_Memset(rg,  0, 0x2430);   // sizeof(rg)
	T4::engine::Mem_Memset(rgp, 0, 0x2280);   // sizeof(rgp)

	// sortedMaterials[] was relocated out of rgp: the memset above no longer clears it, and stale Material* crash the sort.
	if (T4M::g_sortedMaterials)
		T4::engine::Mem_Memset(T4M::g_sortedMaterials, 0, NEW_SORTED_MATERIALS_SIZE * sizeof(DWORD));

	// WaW-only block, no CoD4 equivalent: two qwords cleared, one copied.
	DWORD* src = T4::engine::r_globals_3BED830;
	DWORD* a   = T4::engine::r_globals_3DCB4D0;
	DWORD* b   = T4::engine::r_globals_463E3C8;
	a[0] = 0;      a[1] = 0;        // qword_3DCB4D0
	a[2] = 0;      a[3] = 0;        // qword_3DCB4D8
	b[0] = 0;      b[1] = 0;        // qword_463E3C8
	b[2] = src[0]; b[3] = src[1];   // qword_463E3D0 = qword_3BED830

	T4::engine::RB_InitBackendGlobalStructs();

	// rg.identityPlacement: quat = {0,0,0,1}, origin = {0,0,0}, scale = 1.0
	float* placement = T4::engine::rg_identityPlacement;
	placement[0] = 0.0f; placement[1] = 0.0f; placement[2] = 0.0f; placement[3] = 1.0f;
	placement[4] = 0.0f; placement[5] = 0.0f; placement[6] = 0.0f; placement[7] = 1.0f;

	// rg.identityViewParms: view / projection / viewProjection / inverseViewProjection
	const float* identity = T4::engine::identityMatrix44;
	for (int i = 0; i < 4; ++i)
		memcpy(rg + i * 0x40, identity, 0x40);
}

	void PatchT4_MemoryLimits()
	{
		// Baseline occurrence counts, taken before any immediate is rewritten.
		T4M::RelocScanBefore();

		// increase pool sizes to similar (or greater) t5 sizes.
		T4M::DB_ReallocXAssetPool(T4::engine::ASSET_TYPE_FX, 2048);
		T4M::DB_ReallocXAssetPool(T4::engine::ASSET_TYPE_IMAGE, 8192);
		T4M::DB_ReallocXAssetPool(T4::engine::ASSET_TYPE_LOADED_SOUND, 4096);
		T4M::DB_ReallocXAssetPool(T4::engine::ASSET_TYPE_MATERIAL, 4096);
		// WEAPON: the 256 adds no usable slot, the count is capped elsewhere. The realloc re-sizes the pool at the patched
		// stride (PatchT4MAM_WeaponDef.cpp).
		T4M::DB_ReallocXAssetPool(T4::engine::ASSET_TYPE_WEAPON, 256);
		T4M::DB_ReallocXAssetPool(T4::engine::ASSET_TYPE_XMODEL, 4096);
		T4M::DB_ReallocXAssetPool(T4::engine::ASSET_TYPE_XANIM, 16384);
		T4M::DB_ReallocXAssetPool(T4::engine::ASSET_TYPE_RAWFILE, 2048);
		T4M::DB_ReallocXAssetPool(T4::engine::ASSET_TYPE_PHYSCONSTRAINTS, 256);
		T4M::DB_ReallocXAssetPool(T4::engine::ASSET_TYPE_PHYSPRESET, 256);
		T4M::DB_ReallocXAssetPool(T4::engine::ASSET_TYPE_XMODELPIECES, 256);

		// g_mem size: now kPMemSize in PatchT4Mem.cpp — Hunk_InitMemory is detoured,
		// so these immediates are never executed.
		//*(DWORD*)T4M::GetAddress("g_mem_5F5492") = 0x40000000; //0x14800000
		//*(DWORD*)T4M::GetAddress("g_mem_5F54D1") = 0x40000000; //0x14800000
		//*(DWORD*)T4M::GetAddress("g_mem_5F54DB") = 0x40000000; //0x14800000

		//*(DWORD*)0x5F5492 = 0x26100000; //0x14800000
		//*(DWORD*)0x5F54D1 = 0x26100000; //0x14800000
		//*(DWORD*)0x5F54DB = 0x26100000; //0x14800000

		// change the num of entities available to be spawned in G_Spawn from 1022 to 1500
		// still a W.I.P. is missing array and hash table(?) changes
		//PatchMemory(0x0054EAC3, (PBYTE)"\xDC\x05", 2);

		// XASSET_ENTRY_POOL_SIZE 32767 -> 65535 (max uint16). The vanilla pool (0xA51C50, shared by all asset types) overflows
		// past ~32K loaded assets ("Could not allocate asset"). No room to extend it in place: new pool, 25 references patched.
		// dword_AD1C40 = g_assetEntryPool[0x7FFF].next, the free-list terminator. Index 0 is the null sentinel and the last
		// entry must exist: NEW_ASSET_ENTRY_POOL_SIZE + 1 entries.


		// Allocate new pool (persists for lifetime of process).
		// +1 entry: index NEW_ASSET_ENTRY_POOL_SIZE is the free-list terminator.
		static XAssetEntryPoolEntry* newPool = (XAssetEntryPoolEntry*)VirtualAlloc(
			NULL,
			(NEW_ASSET_ENTRY_POOL_SIZE + 1) * sizeof(XAssetEntryPoolEntry),
			MEM_COMMIT | MEM_RESERVE,
			PAGE_READWRITE);

		if (!newPool) {
			T4::engine::Com_Printf(0, "^1ERROR: Failed to allocate expanded asset entry pool\n");
			return;
		}

		DWORD newPoolAddr = (DWORD)newPool;
		DWORD newPoolAddr10 = (DWORD)&newPool[1]; // pool + 0x10 (unk_A51C60 equivalent)

		// Update T4M's C pointer so DB_ListAssetPool and other T4M code use the new pool
		T4::engine::g_assetEntryPool = newPool;

		// Unprotect .text section pages covering all patch addresses (0x48D340 – 0x48FA30)
		DWORD oldProtect;
		VirtualProtect((LPVOID)T4M::GetAddress("DB_InitAssetEntryPool"), T4M::GetAddress("assetPool_patch_rangeEnd") - T4M::GetAddress("DB_InitAssetEntryPool"), PAGE_EXECUTE_READWRITE, &oldProtect);

		// Immediates 0x00A51C50 / 0x00A51C60, at instr+1 (05, 3D), instr+2 (81 xx, 8D xx, 89 xx) or instr+6 (value of C7 05).

#if 0 // === MIGRATED TO C++ === all 13 functions are detoured, 9 of them in
	  // PatchT4MAM_AssetPool.cpp. Re-enable this block if any of those detours is reverted.
	  // ---- sub_48D340 (DB_InitAssetEntryPool) ----
	  // C7 05 84 78 95 00 [60 1C A5 00] → mov dword_957884, offset unk_A51C60
		*(DWORD*)T4M::GetAddress("assetPool_reloc_48D371") = newPoolAddr10;
		// 8D 88 [60 1C A5 00] → lea ecx, [eax + unk_A51C60]
		*(DWORD*)T4M::GetAddress("assetPool_reloc_48D382") = newPoolAddr10;
		// 89 88 [50 1C A5 00] → mov [eax + dword_A51C50], ecx
		*(DWORD*)T4M::GetAddress("assetPool_reloc_48D388") = newPoolAddr;
		// 3D [F0 FF 07 00] → cmp eax, 7FFF0h  →  change limit to 0xFFFF0
		*(DWORD*)T4M::GetAddress("assetPool_limit_48D390") = NEW_ASSET_ENTRY_POOL_SIZE * 0x10; // 65535 * 0x10 = 0xFFFF0
		// C7 05 [40 1C AD 00] [00 00 00 00] → mov dword_AD1C40, 0
		// Free-list terminator: relocated to newPool[NEW_ASSET_ENTRY_POOL_SIZE].next.
		*(DWORD*)T4M::GetAddress("assetPool_reloc_48D398") = newPoolAddr + NEW_ASSET_ENTRY_POOL_SIZE * 0x10;

		// ---- sub_48D560 (DB_EnumXAssets) ----
		// 05 [50 1C A5 00] → add eax, offset dword_A51C50
		*(DWORD*)T4M::GetAddress("assetPool_reloc_48D5B8") = newPoolAddr;
		// 81 C6 [50 1C A5 00] → add esi, offset dword_A51C50
		*(DWORD*)T4M::GetAddress("assetPool_reloc_48D5E5") = newPoolAddr;

		// ---- sub_48D760 ----
		// 05 [50 1C A5 00] → add eax, offset dword_A51C50
		*(DWORD*)T4M::GetAddress("assetPool_reloc_48D784") = newPoolAddr;

		// ---- sub_48D7D0 ----
		// 81 C6 [50 1C A5 00] → add esi, offset dword_A51C50
		*(DWORD*)T4M::GetAddress("assetPool_reloc_48D7F5") = newPoolAddr;
		// 81 C6 [50 1C A5 00] → add esi, offset dword_A51C50
		*(DWORD*)T4M::GetAddress("assetPool_reloc_48D848") = newPoolAddr;

		// ---- sub_48D860 (DB_LinkXAssetEntry) ----
		// 81 EA [50 1C A5 00] → sub edx, offset dword_A51C50
		*(DWORD*)T4M::GetAddress("assetPool_reloc_48D90F") = newPoolAddr;

		// ---- sub_48DEA0 ----
		// 05 [50 1C A5 00] → add eax, offset dword_A51C50
		*(DWORD*)T4M::GetAddress("assetPool_reloc_48DEF4") = newPoolAddr;

		// ---- sub_48DF60 (DB_GetAllXAssetOfType) ----
		// 05 [50 1C A5 00] → add eax, offset dword_A51C50
		*(DWORD*)T4M::GetAddress("assetPool_reloc_48DFB4") = newPoolAddr;

		// ---- sub_48DFF0 (DB_LinkXAssetEntryOverrideAware) ----
		// 81 C6 [50 1C A5 00] → add esi, offset dword_A51C50
		*(DWORD*)T4M::GetAddress("assetPool_reloc_48E059") = newPoolAddr;
		// 81 EA [50 1C A5 00] → sub edx, offset dword_A51C50
		*(DWORD*)T4M::GetAddress("assetPool_reloc_48E115") = newPoolAddr;
		// 05 [50 1C A5 00] → add eax, offset dword_A51C50
		*(DWORD*)T4M::GetAddress("assetPool_reloc_48E1C2") = newPoolAddr;
		// 81 EF [50 1C A5 00] → sub edi, offset dword_A51C50
		*(DWORD*)T4M::GetAddress("assetPool_reloc_48E1E8") = newPoolAddr;
		// 81 EA [50 1C A5 00] → sub edx, offset dword_A51C50
		*(DWORD*)T4M::GetAddress("assetPool_reloc_48E292") = newPoolAddr;

		// ---- sub_48E370 ----
		// 05 [50 1C A5 00] → add eax, offset dword_A51C50
		*(DWORD*)T4M::GetAddress("assetPool_reloc_48E3A6") = newPoolAddr;

		// ---- sub_48F340 (DB_UnloadZoneAssets) ----
		// 81 C6 [50 1C A5 00] → add esi, offset dword_A51C50
		*(DWORD*)T4M::GetAddress("assetPool_reloc_48F378") = newPoolAddr;
		// 81 C7 [50 1C A5 00] → add edi, offset dword_A51C50
		*(DWORD*)T4M::GetAddress("assetPool_reloc_48F4D4") = newPoolAddr;
		// 81 C7 [50 1C A5 00] → add edi, offset dword_A51C50
		*(DWORD*)T4M::GetAddress("assetPool_reloc_48F558") = newPoolAddr;

		// ---- sub_48F670 ----
		// 81 C6 [50 1C A5 00] → add esi, offset dword_A51C50
		*(DWORD*)T4M::GetAddress("assetPool_reloc_48F68C") = newPoolAddr;

		// ---- sub_48F6E0 ----
		// 05 [50 1C A5 00] → add eax, offset dword_A51C50
		*(DWORD*)T4M::GetAddress("assetPool_reloc_48F704") = newPoolAddr;

		// ---- sub_48F9B0 (DB_PostUnloadCleanup) ----
		// 05 [50 1C A5 00] → add eax, offset dword_A51C50
		*(DWORD*)T4M::GetAddress("assetPool_reloc_48F9D4") = newPoolAddr;
		// 81 C6 [50 1C A5 00] → add esi, offset dword_A51C50
		*(DWORD*)T4M::GetAddress("assetPool_reloc_48FA28") = newPoolAddr;
#endif // === MIGRATED TO C++ (all 13 g_assetEntryPool functions detoured) ===

		// No-op today (Main_UnprotectModule already turns the whole image RWX), kept paired.
		VirtualProtect((LPVOID)T4M::GetAddress("DB_InitAssetEntryPool"), T4M::GetAddress("assetPool_patch_rangeEnd") - T4M::GetAddress("DB_InitAssetEntryPool"), oldProtect, &oldProtect);

		// rgp.sortedMaterials[2048] overflow: R_LoadWorld (sub_705070) and sub_719F40 fill it through sub_48DF60, which ignores
		// its max argument. With the material pool at 4096 it clobbers materialCount / needSortMaterials / world (crashes at
		// 0x719A2E, 0x491500). The array moves to a larger buffer, 11 references patched.
		//
		// NOT patched on purpose:
		//   0x6D69EB       memset(rgp, 0, 0x2280): whole-struct clear. The relocated array is cleared by the
		//                  R_InitGlobalStructs detour.
		//   dword_3BF3884  rgp.materialCount: only corrupted by the overrun, in sync with both vanilla resets.
		//
		// KNOWN LIMIT: Material_SetSortedIndex (sub_6E9900) packs the index on 11 bits of drawSurf: past 2048 materials it wraps
		// silently. Going further means widening that bitfield.


		DWORD* newSortedMaterials = (DWORD*)VirtualAlloc(
			NULL,
			NEW_SORTED_MATERIALS_SIZE * sizeof(DWORD),
			MEM_COMMIT | MEM_RESERVE,
			PAGE_READWRITE);

		if (!newSortedMaterials) {
			T4::engine::Com_Printf(0, "^1ERROR: Failed to allocate expanded sortedMaterials array\n");
			return;
		}

		T4M::g_sortedMaterials = newSortedMaterials;   // R_InitGlobalStructs recon clears it
		DWORD newMaterialsAddr = (DWORD)newSortedMaterials;

		// Renderer .text pages covering the patched sites (lowest: 0x6DC964).
		DWORD oldProtect2;
		VirtualProtect((LPVOID)T4M::GetAddress("sortedMaterials_patch_rangeStart"), T4M::GetAddress("sortedMaterials_patch_rangeEnd") - T4M::GetAddress("sortedMaterials_patch_rangeStart"), PAGE_EXECUTE_READWRITE, &oldProtect2);

		// --- 11 references to rgp.sortedMaterials (VA of the immediate) ---

		// 8B 04 85 [80 18 BF 03] → mov eax, dword_3BF1880[eax*4]
		*(DWORD*)T4M::GetAddress("sortedMaterials_reloc_6DC964") = newMaterialsAddr;
		// 8B 14 95 [80 18 BF 03] → mov edx, dword_3BF1880[edx*4]
		*(DWORD*)T4M::GetAddress("sortedMaterials_reloc_6DCA8C") = newMaterialsAddr;
		// 89 0C 85 [80 18 BF 03] → mov dword_3BF1880[eax*4], ecx
		*(DWORD*)T4M::GetAddress("sortedMaterials_reloc_6E993D") = newMaterialsAddr;
		// 68 [80 18 BF 03] → push offset dword_3BF1880  (R_LoadWorld)
		*(DWORD*)T4M::GetAddress("sortedMaterials_reloc_705784") = newMaterialsAddr;
		// 68 [80 18 BF 03] → push offset dword_3BF1880  (R_LoadWorld sort call)
		*(DWORD*)T4M::GetAddress("sortedMaterials_reloc_70579F") = newMaterialsAddr;
		// 68 [80 18 BF 03] → push offset dword_3BF1880  (sub_719F40)
		*(DWORD*)T4M::GetAddress("sortedMaterials_reloc_719F52") = newMaterialsAddr;
		// 68 [80 18 BF 03] → push offset dword_3BF1880  (sub_719F40 sort call)
		*(DWORD*)T4M::GetAddress("sortedMaterials_reloc_719F6D") = newMaterialsAddr;
		// 8B 04 85 [80 18 BF 03] → mov eax, dword_3BF1880[eax*4]
		*(DWORD*)T4M::GetAddress("sortedMaterials_reloc_741C11") = newMaterialsAddr;
		// 8B 1C 85 [80 18 BF 03] → mov ebx, dword_3BF1880[eax*4]
		*(DWORD*)T4M::GetAddress("sortedMaterials_reloc_741C98") = newMaterialsAddr;
		// 8B 04 85 [80 18 BF 03] → mov eax, dword_3BF1880[eax*4]
		*(DWORD*)T4M::GetAddress("sortedMaterials_reloc_741EB7") = newMaterialsAddr;
		// 8B 2C 85 [80 18 BF 03] → mov ebp, dword_3BF1880[eax*4]
		*(DWORD*)T4M::GetAddress("sortedMaterials_reloc_74200E") = newMaterialsAddr;

		// Same pairing as the asset-pool block above, same no-op caveat.
		VirtualProtect((LPVOID)T4M::GetAddress("sortedMaterials_patch_rangeStart"), T4M::GetAddress("sortedMaterials_patch_rangeEnd") - T4M::GetAddress("sortedMaterials_patch_rangeStart"), oldProtect2, &oldProtect2);

		// All relocations done — verify every claimed site actually moved.
		T4M::RelocScanAfter();

		// Observation only: samples the outgoing map's rgp.materialCount at 0x6E9D3A, for `listassetcaps`.
		static auto materialCount_reset_hook = safetyhook::create_mid(
			T4M::GetAddress("materialCount_reset_hook"), [](SafetyHookContext&) {
				const DWORD count = T4M::CurrentMaterialCount();
				if (count > T4M::g_materialCountPeak)
					T4M::g_materialCountPeak = count;
			});

		// Own R_InitGlobalStructs so the relocated sortedMaterials is cleared on
		// every renderer reset, the way the vanilla rgp memset used to do it.
		Detours::X86::DetourFunction((uintptr_t)T4M::GetAddress("R_InitGlobalStructs"),
			(uintptr_t)&T4_Reconstructed::R_InitGlobalStructs, Detours::X86Option::USE_JUMP);

		// The 800h pushed at 0x70577F and 0x719F4D is dead: sub_48DF60 never reads its third argument.

		// G_Spawn limit (sub_54EAB0): "cmp ecx, 3FEh" at 0x54EAC1 caps the entity index at 1021. Would be raised to
		// NEW_MAX_GENTITIES - 2, with the array relocated by PatchT4_GEntityPool(). Disabled below.

		// Mid-hook in place of "cmp ecx, 3FEh; jnz loc_54EAF2", ecx = numGEntities. The 0x3FF sentinels dword_18F7910 /
		// dword_18F794C (sub_54DDC0, sub_54EDC0) need no change.
		/*
		static auto GSpawn_limit_hook = safetyhook::create_mid(T4M::GetAddress("GSpawn_limit_hook"), [](SafetyHookContext& ctx) {
			// ctx.ecx = numGEntities. Redirect eip to skip or enter the error path.
			if (ctx.ecx < (DWORD)(NEW_MAX_GENTITIES - 2)) {
				ctx.eip = T4M::GetAddress("GSpawn_alloc_eip"); // allocation path (loc_54EAF2)
			} else {
				ctx.eip = T4M::GetAddress("GSpawn_error_eip"); // error path ("G_Spawn: no free entities")
			}
		});
		Com_Printf(0, "[T4M] G_Spawn limit patched to %d (mid-hook)\n", NEW_MAX_GENTITIES - 2);
		T4M::PatchT4_GEntityPool();
		*/
		// Localized string hash table (0x2350428, 1023 WORD entries): address in the lea at 0x54A20C, bound 0x3FF pushed at
		// 0x54A2F3 and 0x54A330. Disabled below.

		/*
		static WORD* newStringTable = (WORD*)VirtualAlloc(
			NULL,
			(DWORD)NEW_MAX_LOCALIZED * sizeof(WORD),
			MEM_COMMIT | MEM_RESERVE,
			PAGE_READWRITE);

		if (newStringTable) {
			DWORD newStrBase = (DWORD)newStringTable;

			// Patch "lea ecx, ds:2350428h[ecx*2]" → redirect to new table
			// Encoding: 8D 0C 4D [imm32] at 0x54A209; address immediate at 0x54A20C
			*(DWORD*)T4M::GetAddress("strTable_base_54A20C") = newStrBase;

			// Patch first "push 3FFh" (limit arg to sub_54A1A0)
			// Encoding: 68 [imm32]; immediate at 0x54A2F3
			*(DWORD*)T4M::GetAddress("strTable_bound_54A2F3") = (DWORD)(NEW_MAX_LOCALIZED - 1); // 4095 = 0xFFF

			// Patch second "push 3FFh" (limit arg to sub_54A1A0)
			// Encoding: 68 [imm32]; immediate at 0x54A330
			*(DWORD*)T4M::GetAddress("strTable_bound_54A330") = (DWORD)(NEW_MAX_LOCALIZED - 1); // 4095 = 0xFFF

			Com_Printf(0, "[T4M] Localized string table expanded: new limit=%d\n",
					   NEW_MAX_LOCALIZED - 1);
		} else {
			Com_Printf(0, "^1ERROR: Failed to allocate expanded localized string table\n");
		}
			*/
	}