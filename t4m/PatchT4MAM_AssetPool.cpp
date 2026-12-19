// ==========================================================
// T4M project
//
// Component: clientdll
// Purpose: g_assetEntryPool in C++: faithful ports of the functions that hardcoded the pool base
//          (0xA51C50). Reading T4::engine::g_assetEntryPool instead is their only change.
// ==========================================================

#include "StdInc.h"
#include "T4.h"
#include "Hooking.h"

using namespace T4::engine;

namespace
{
	const int kHashBuckets = 0x8000; // db_hashTable size (0x10000 bytes / 2)
	const int kAssetTypeCount = 0x8C / 4; // 35 asset types (vanilla loop 0..0x8C step 4)
	// MUST equal NEW_ASSET_ENTRY_POOL_SIZE in PatchT4MemoryLimits.cpp (the pool is
	// VirtualAlloc'd there with size+1 entries; here we build its free list).
	const int kAssetEntryPoolSize = 65535;

	// entry = &g_assetEntryPool[index]  (the vanilla "shl 4; add 0xA51C50").
	inline XAssetEntry* Entry(unsigned int index)
	{
		return &g_assetEntryPool[index].entry;
	}
}

namespace T4_Reconstructed
{
	// WaW sub_48F6E0 — cdecl(). Clears the inuse flag on every loaded asset entry
	// (called under the writer lock during a reload). Reference: 0x48F704.
	extern "C" void __cdecl DB_ClearInuseFlags()
	{
		DB_PostLoadXZone(); // sub_5A3320
		for (int h = 0; h < kHashBuckets; ++h)
		{
			unsigned short idx = db_hashTable[h];
			while (idx)
			{
				XAssetEntry* e = Entry(idx);
				e->inuse = false;
				idx = e->nextHash;
			}
		}
	}

	// WaW sub_48DF60 — cdecl(type, out). Headers of every entry of a type (out may be NULL), returns the count.
	extern "C" int __cdecl DB_GetAllXAssetOfType(int type, void** out)
	{
		T4M::DB_ReaderAcquire();
		int count = 0;
		for (int h = 0; h < kHashBuckets; ++h)
		{
			unsigned short idx = db_hashTable[h];
			while (idx)
			{
				XAssetEntry* e = Entry(idx);
				if ((int)e->asset.type == type)
				{
					if (out)
						out[count] = e->asset.header.data;
					++count;
				}
				idx = e->nextHash;
			}
		}
		T4M::DB_ReaderRelease();
		return count;
	}

	// WaW sub_48D560 — cdecl(type, callback, data, includeOverride). callback(header, data) for every entry of a type, and
	// for its nextOverride chain if includeOverride.
	extern "C" void __cdecl DB_EnumXAssets(
		int type, void(__cdecl* callback)(void* header, void* data), void* data, char includeOverride)
	{
		T4M::DB_ReaderAcquire();
		for (int h = 0; h < kHashBuckets; ++h)
		{
			unsigned short idx = db_hashTable[h];
			while (idx)
			{
				XAssetEntry* e = Entry(idx);
				if ((int)e->asset.type == type)
				{
					callback(e->asset.header.data, data);
					if (includeOverride)
					{
						unsigned short ov = e->nextOverride;
						while (ov)
						{
							XAssetEntry* oe = Entry(ov);
							callback(oe->asset.header.data, data);
							ov = oe->nextOverride;
						}
					}
				}
				idx = e->nextHash;
			}
		}
		T4M::DB_ReaderRelease();
	}

	// WaW sub_48DEA0 — cdecl(type, name). Returns 1 if no zone-owned entry for
	// (type, name) exists (not found, or found with zoneIndex 0). Reference: 0x48DEF4.
	extern "C" char __cdecl DB_AssetIsUnowned(int type, const char* name)
	{
		unsigned int bucket = T4_Reconstructed::DB_HashAssetName(type, name);
		T4M::DB_ReaderAcquire();
		unsigned short idx = db_hashTable[bucket];
		while (idx)
		{
			XAssetEntry* e = Entry(idx);
			if ((int)e->asset.type == type && T4M::Q_stricmpn(T4M::GetName(e), name, 0x7FFFFFFF) == 0)
			{
				char unowned = (char)(e->zoneIndex == 0);
				T4M::DB_ReaderRelease();
				return unowned;
			}
			idx = e->nextHash;
		}
		T4M::DB_ReaderRelease();
		return 1;
	}

	// WaW sub_48E370 — usercall(type@esi, header@stack). Marks the entry matching
	// (type, header) as inuse. Reference: 0x48E3A6.
	extern "C" void __cdecl DB_SetInuseByHeader(int type, void* header)
	{
		XAssetHeader h;
		h.data = header;
		const char* name = DB_XAssetGetNameHandlers[type](&h);
		unsigned int bucket = T4_Reconstructed::DB_HashAssetName(type, name);
		unsigned short idx = db_hashTable[bucket];
		while (idx)
		{
			XAssetEntry* e = Entry(idx);
			if ((int)e->asset.type == type && e->asset.header.data == header)
			{
				e->inuse = true;
				return;
			}
			idx = e->nextHash;
		}
	}

	// WaW sub_48F670 — cdecl(). Full unload, under the writer lock: frees every asset, rebuilds the free list, clears the
	// hash table.
	extern "C" void __cdecl DB_CleanupAssetRefs()
	{
		for (int b = 0; b < kHashBuckets; ++b)
		{
			unsigned short idx = db_hashTable[b];
			while (idx)
			{
				*g_assetRefCount -= 1;
				XAssetEntryPoolEntry* pe = &g_assetEntryPool[idx];
				XAssetEntry*          e  = &pe->entry;
				int                   type   = (int)e->asset.type;
				void*                 header = e->asset.header.data;
				unsigned short        next   = e->nextHash;

				DB_XAssetFreeHandlers[type](DB_XAssetPool[type], header);

				XAssetEntryPoolEntry* oldHead = *g_freeAssetEntries;
				*g_freeAssetEntries = pe;
				pe->next = oldHead;
				idx = next;
			}
			db_hashTable[b] = 0;
		}
	}

	// WaW sub_48D340 — cdecl(). Inits the per-type pools and builds the free list. Base and count are C++ values
	// (kAssetEntryPoolSize) instead of the immediates 0xA51C50 / 0x7FFF0.
	extern "C" void __cdecl DB_InitAssetEntryPool()
	{
		for (int type = 0; type < kAssetTypeCount; ++type)
			if (DB_XAssetPool[type])
				DB_XAssetPoolInitHandlers[type](DB_XAssetPool[type], (int)g_poolSize[type]);

		XAssetEntryPoolEntry* pool = &g_assetEntryPool[0];
		*g_freeAssetEntries = &pool[1];                       // g_freeAssetEntries = &pool[1]
		for (int i = 1; i < kAssetEntryPoolSize; ++i)
			pool[i].next = &pool[i + 1];
		pool[kAssetEntryPoolSize].next = nullptr;             // free-list terminator
	}

	// WaW sub_48F9B0 — cdecl(). Post-unload cleanup: in-use handler on every owned entry, then each hash chain compacted
	// (dead unreferenced entries freed, dead referenced ones lose their name registration).
	extern "C" void __cdecl DB_PostUnloadCleanup()
	{
		SL_TransferSystem();

		// Pass 1 — in-use handler dispatch for still-owned entries.
		for (int b = 0; b < kHashBuckets; ++b)
		{
			unsigned short idx = db_hashTable[b];
			while (idx)
			{
				XAssetEntry* e = Entry(idx);
				if (e->zoneIndex != 0)
				{
					*g_inuseEntry  = e;
					*g_inuseHeader = &e->asset.header;
					DB_InUseHandlerDispatch();
				}
				idx = e->nextHash;
			}
		}

		// Pass 2 — compact each chain. `link` points at the uint16 that references
		// the current entry (bucket head, then successive nextHash fields).
		for (int b = 0; b < kHashBuckets; ++b)
		{
			unsigned short* link = &db_hashTable[b];
			while (*link)
			{
				XAssetEntryPoolEntry* pe = &g_assetEntryPool[*link];
				XAssetEntry*          e  = &pe->entry;

				if (e->zoneIndex != 0)
				{
					link = &e->nextHash;               // owned: keep
				}
				else if (e->inuse)
				{
					// Dead but still referenced: clear its name registration.
					int         type   = (int)e->asset.type;
					const char* name   = DB_XAssetGetNameHandlers[type](&e->asset.header);
					int         len    = (int)strlen(name) + 1;
					int         handle = (int)SL_GetStringOfSize((scriptInstance_t)0, name, 4, (unsigned int)len);
					const char* nameRef = handle ? (T4M::MT_NodePtr(0, handle) + 4) : nullptr;
					DB_XAssetSetNameHandlers[type](&e->asset.header, nameRef);
					link = &e->nextHash;               // keep
				}
				else
				{
					// Dead + unreferenced: unlink, free, return to the free list.
					*link = e->nextHash;
					*g_assetRefCount -= 1;
					int type = (int)e->asset.type;
					DB_XAssetFreeHandlers[type](DB_XAssetPool[type], e->asset.header.data);
					XAssetEntryPoolEntry* oldHead = *g_freeAssetEntries;
					*g_freeAssetEntries = pe;
					pe->next = oldHead;
				}
			}
		}

		SL_ShutdownSystem((scriptInstance_t)0, 8);    // 0x48FAE5: frees the unloaded zones' names (user 8)
	}
}

// @wrapper — usercall(type@esi, header@stack) -> cdecl. Detoured over sub_48E370.
__declspec(naked) void W_DB_SetInuseByHeader()
{
	__asm
	{
		mov  ecx, [esp + 4]   // header (caller's stack arg)
		push ecx
		push esi              // type
		call T4_Reconstructed::DB_SetInuseByHeader
		add  esp, 8
		ret
	}
}

// @wrapper — sub_48D7D0, usercall(type@edi) -> cdecl.
__declspec(naked) void W_DB_FindDefaultAsset()
{
	__asm
	{
		push edi              // type
		call T4_Reconstructed::DB_FindDefaultAsset
		add  esp, 4
		ret
	}
}

// USE_JUMP: the vanilla bodies become unreachable.
void PatchT4_AssetPool()
{
	using Detours::X86::DetourFunction;
	const Detours::X86Option J = Detours::X86Option::USE_JUMP;

	DetourFunction(T4M::GetAddress("DB_EnumXAssets_48D560"),   (uintptr_t)&T4_Reconstructed::DB_EnumXAssets, J);
	DetourFunction(T4M::GetAddress("DB_GetAllXAssetOfType"),   (uintptr_t)&T4_Reconstructed::DB_GetAllXAssetOfType, J);
	DetourFunction(T4M::GetAddress("DB_ClearInuseFlags"),      (uintptr_t)&T4_Reconstructed::DB_ClearInuseFlags, J);
	DetourFunction(T4M::GetAddress("DB_EnumXAssets_FastFile"), (uintptr_t)&T4_Reconstructed::DB_AssetIsUnowned, J); // 0x48DEA0
	DetourFunction(T4M::GetAddress("DB_CleanupAssetRefs"),     (uintptr_t)&T4_Reconstructed::DB_CleanupAssetRefs, J);
	DetourFunction(T4M::GetAddress("DB_InitAssetEntryPool"),   (uintptr_t)&T4_Reconstructed::DB_InitAssetEntryPool, J);
	DetourFunction(T4M::GetAddress("DB_PostUnloadCleanup"),    (uintptr_t)&T4_Reconstructed::DB_PostUnloadCleanup, J);
	DetourFunction(T4M::GetAddress("DB_SetInuseByHeader"),     (uintptr_t)&W_DB_SetInuseByHeader, J); // usercall type@esi
	DetourFunction(T4M::GetAddress("DB_FindDefaultAsset"),     (uintptr_t)&W_DB_FindDefaultAsset, J); // usercall type@edi
}
