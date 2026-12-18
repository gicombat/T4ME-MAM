// Script memory: string table and memory tree enlarged, plus diagnostics.
//   String table : 25 000 -> 65 536 entries per instance. scrStringGlob_t[2] moved to a VirtualAlloc
//                  block; 51 address fields and 16 size constants of the SL_* functions rewritten
//                  (CSV slTable_*). hash % 65535 + 1 keeps every index in 16 bits.
//   Memory tree  : nodes 12 -> 24 bytes (768 KB -> 1.5 MB per instance; the 16-bit node index is the
//                  script string id, so the node count cannot grow). scrMemTreeGlob_t[2] moved to a
//                  VirtualAlloc block; 828 byte edits on 786 instructions (CSV mt24_*, table in
//                  PatchT4MAM_ScriptStrings_mt24.inl, generated and emulator-checked by R&D tools/mt24).
//                  T4M code goes through T4M::MT_NodePtr / T4M::mtNodeSize.
//   Both relocations verify every site first and write nothing on a mismatch (all-or-nothing).
//   sl_dump      : writes t4m_sl_dump_<date>_<time>_<n>.txt (summary per instance / user bit, biggest name
//                  families, then every live string with its refcount and user mask)
//   Errors       : "exceeded maximum number of script strings" and "failed memory allocation for script
//                  usage" each dump once, just before the vanilla error. The memory-tree dump also records
//                  the requested size and the return addresses found on the stack.
#include "StdInc.h"
#include "MemoryMgr.h"
#include <safetyhook.hpp>
#include <algorithm>

namespace
{
	constexpr int      kInstances   = 2;            // 0 = server GSC, 1 = client CSC
	constexpr unsigned kStatMask    = 0x30000;      // HASH_STAT_MASK (0 = free)
	constexpr int      kTopFamilies = 40;
	constexpr int      kNodeBits    = 16;           // MT_NODE_BITS
	constexpr int      kNodeCount   = 1 << kNodeBits;

	constexpr DWORD kVanillaTreeStride = 0xC0380;                // nodes, leftBits / numBits / logBits, head[17]
	constexpr DWORD kVanillaNodeBytes  = kNodeCount * 12;
	constexpr DWORD kTreeMetaHead      = 0x300;                  // head[] offset after the nodes
	constexpr DWORD kNewNodeSize       = 24;
	constexpr DWORD kNewNodeBytes      = kNodeCount * kNewNodeSize;
	constexpr DWORD kTreeStride        = kNewNodeBytes + (kVanillaTreeStride - kVanillaNodeBytes);

	struct TreeEdit
	{
		const char* key;
		BYTE        fieldOfs;
		BYTE        size;
		bool        relocated;
		DWORD       vanilla;      // offset from gScrMemTreeGlob when relocated
		DWORD       value;
	};

	const TreeEdit kTreeEdits[] =
	{
#include "PatchT4MAM_ScriptStrings_mt24.inl"
	};

	DWORD RemapTreeOffset(DWORD vanillaOfs)
	{
		const DWORD inst = vanillaOfs / kVanillaTreeStride;
		const DWORD r    = vanillaOfs % kVanillaTreeStride;
		return inst * kTreeStride + (r < kVanillaNodeBytes ? r : r - kVanillaNodeBytes + kNewNodeBytes);
	}

	void EnlargeMemoryTree()
	{
		const uintptr_t vanilla = T4M::GetAddress("gScrMemTreeGlob");
		if (!vanilla)
			return;

		// MT_Init has not run yet (we are ahead of the exe entry point): mt_buffer[] still null.
		for (int inst = 0; inst < kInstances; ++inst)
			if ((&T4::engine::gScrMemTreePub)[inst].mt_buffer)
				return;

		for (const TreeEdit& e : kTreeEdits)
		{
			const uintptr_t va = T4M::GetAddress(e.key);
			if (!va)
				return;
			const DWORD expect = e.relocated ? static_cast<DWORD>(vanilla) + e.vanilla : e.vanilla;
			const DWORD cur = (e.size == 1) ? *reinterpret_cast<const BYTE*>(va + e.fieldOfs)
			                                : *reinterpret_cast<const DWORD*>(va + e.fieldOfs);
			if (cur != expect)
				return;
		}

		BYTE* tree = static_cast<BYTE*>(VirtualAlloc(nullptr, kInstances * kTreeStride, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
		if (!tree)
			return;

		for (const TreeEdit& e : kTreeEdits)
		{
			const uintptr_t at = T4M::GetAddress(e.key) + e.fieldOfs;
			const DWORD value = e.relocated ? static_cast<DWORD>(reinterpret_cast<uintptr_t>(tree)) + RemapTreeOffset(e.vanilla) : e.value;
			if (e.size == 1)
				Memory::VP::Patch<BYTE>(at, static_cast<BYTE>(value));
			else
				Memory::VP::Patch<DWORD>(at, value);
		}
		T4M::mtNodeSize = kNewNodeSize;
	}

	constexpr DWORD kVanillaEntries    = 25000;
	constexpr DWORD kVanillaTableBytes = kVanillaEntries * 8;   // 0x30D40, then inited / nextFreeEntry
	constexpr DWORD kVanillaStride     = 0x30D80;
	constexpr DWORD kNewEntries        = 0x10000;
	constexpr DWORD kNewTableBytes     = kNewEntries * 8;
	constexpr DWORD kNewStride         = kNewTableBytes + 0x40;
	constexpr DWORD kNewEntryStride    = kNewStride / 8;
	static_assert(kNewStride % 8 == 0, "entry-indexed stride");

	struct AddrField
	{
		const char* key;
		BYTE        fieldOfs;
		DWORD       vanillaOfs;   // from gScrStringGlob
	};

	struct SizeField
	{
		const char* key;
		BYTE        fieldOfs;
		BYTE        size;
		DWORD       expect;
		DWORD       value;
	};

	const AddrField kAddrFields[] =
	{
		{ "slTable_5FEA17", 2, 0x30D40 },
		{ "slTable_5FEA1F", 2, 0x30D40 },
		{ "slTable_5FEA25", 2, 0x61AC0 },
		{ "slTable_5FEA2D", 2, 0x61AC0 },
		{ "slTable_68DA10", 2, 0x00000 },
		{ "slTable_68DA20", 2, 0x00010 },
		{ "slTable_68DA36", 3, 0x00000 },
		{ "slTable_68DA6E", 2, 0x00004 },
		{ "slTable_68DA74", 2, 0x30D40 },
		{ "slTable_68DAC0", 3, 0x00000 },
		{ "slTable_68DBBC", 3, 0x00000 },
		{ "slTable_68DC90", 3, 0x00000 },
		{ "slTable_68DCC2", 3, 0x00000 },
		{ "slTable_68DCD4", 3, 0x00000 },
		{ "slTable_68DE87", 3, 0x00000 },
		{ "slTable_68DFB8", 3, 0x00000 },
		{ "slTable_68E08D", 3, 0x00000 },
		{ "slTable_68E0B0", 2, 0x00000 },
		{ "slTable_68E0B8", 2, 0x00000 },
		{ "slTable_68E0F3", 4, 0x00000 },
		{ "slTable_68E0FD", 3, 0x00000 },
		{ "slTable_68E106", 3, 0x00004 },
		{ "slTable_68E146", 3, 0x00000 },
		{ "slTable_68E155", 3, 0x00000 },
		{ "slTable_68E1CA", 3, 0x00000 },
		{ "slTable_68E1DE", 3, 0x00000 },
		{ "slTable_68E1E5", 3, 0x00004 },
		{ "slTable_68E1F7", 4, 0x00000 },
		{ "slTable_68E1FF", 3, 0x00000 },
		{ "slTable_68E219", 4, 0x00000 },
		{ "slTable_68E223", 3, 0x00000 },
		{ "slTable_68E238", 2, 0x00000 },
		{ "slTable_68E27B", 4, 0x00000 },
		{ "slTable_68E28D", 3, 0x00000 },
		{ "slTable_68E296", 3, 0x00004 },
		{ "slTable_68E2A3", 3, 0x00000 },
		{ "slTable_68E2B7", 3, 0x00000 },
		{ "slTable_68E5A1", 3, 0x00000 },
		{ "slTable_68E5D7", 3, 0x00000 },
		{ "slTable_68E5FD", 2, 0x30D44 },
		{ "slTable_68E61E", 3, 0x00004 },
		{ "slTable_68E625", 3, 0x00000 },
		{ "slTable_68E633", 3, 0x00000 },
		{ "slTable_68E642", 3, 0x00000 },
		{ "slTable_68E64F", 2, 0x00000 },
		{ "slTable_68E655", 2, 0x00000 },
		{ "slTable_68E666", 3, 0x00004 },
		{ "slTable_68E8E9", 2, 0x00008 },
		{ "slTable_68E935", 2, 0x30D44 },
		{ "slTable_68E98E", 2, 0x30D44 },
		{ "slTable_68E9DE", 1, 0x00014 },
	};

	const SizeField kSizeFields[] =
	{
		{ "slTable_68D9C5", 1, 4, 0x53E3B20D, 0x80008001 },     // hash: x / 24999 -> x / 65535 (magic)
		{ "slTable_68D9CC", 2, 1, 0x0D,       15 },             //       shr edx, s
		{ "slTable_68D9CF", 2, 4, 0x61A7,     0xFFFF },
		{ "slTable_68D9E2", 1, 4, 0x61A7,     0xFFFF },
		{ "slTable_68DA08", 2, 4, kVanillaStride, kNewStride },
		{ "slTable_68DA61", 2, 4, 0x61A8,     kNewEntries },    // SL_Init free-list bound (loop unrolled by 3)
		{ "slTable_68DAAA", 2, 4, kVanillaStride / 8, kNewEntryStride },
		{ "slTable_68DE6A", 2, 4, kVanillaStride / 8, kNewEntryStride },
		{ "slTable_68E0AA", 2, 4, kVanillaStride, kNewStride },
		{ "slTable_68E232", 2, 4, kVanillaStride, kNewStride },
		{ "slTable_68E58F", 2, 4, kVanillaStride / 8, kNewEntryStride },
		{ "slTable_68E5F7", 2, 4, kVanillaStride, kNewStride },
		{ "slTable_68E649", 2, 4, kVanillaStride, kNewStride },
		{ "slTable_68E8E3", 2, 4, kVanillaStride, kNewStride },
		{ "slTable_68E8F3", 4, 4, 0x61A7,     0xFFFF },         // SL_ShutdownSystem entry count
		{ "slTable_68E9E3", 1, 4, 0x208D,     0x5555 },         // SL_TransferSystem count / 3
	};

	BYTE* s_tableBase    = nullptr;
	DWORD s_tableStride  = kVanillaStride;
	DWORD s_tableEntries = kVanillaEntries;
	bool  s_relocated    = false;

	int  s_dumpIndex      = 0;
	bool s_overflowDumped = false;
	bool s_mtErrorDumped  = false;

	DWORD RemapOffset(DWORD vanillaOfs)
	{
		const DWORD inst = vanillaOfs / kVanillaStride;
		const DWORD r    = vanillaOfs % kVanillaStride;
		const DWORD ofs  = (r < kVanillaTableBytes) ? r : kNewTableBytes + (r - kVanillaTableBytes);
		return inst * kNewStride + ofs;
	}

	void RelocateStringTable()
	{
		const uintptr_t vanilla = T4M::GetAddress("gScrStringGlob");
		s_tableBase = reinterpret_cast<BYTE*>(vanilla);
		if (!vanilla)
			return;

		// SL_Init has not run yet (we are ahead of the exe entry point); refuse otherwise.
		for (int inst = 0; inst < kInstances; ++inst)
			if (s_tableBase[inst * kVanillaStride + kVanillaTableBytes])
				return;

		for (const AddrField& f : kAddrFields)
		{
			const uintptr_t va = T4M::GetAddress(f.key);
			if (!va || *reinterpret_cast<const DWORD*>(va + f.fieldOfs) != vanilla + f.vanillaOfs)
				return;
		}
		for (const SizeField& f : kSizeFields)
		{
			const uintptr_t va = T4M::GetAddress(f.key);
			if (!va)
				return;
			const DWORD cur = (f.size == 1) ? *reinterpret_cast<const BYTE*>(va + f.fieldOfs)
			                                : *reinterpret_cast<const DWORD*>(va + f.fieldOfs);
			if (cur != f.expect)
				return;
		}

		BYTE* table = static_cast<BYTE*>(VirtualAlloc(nullptr, kInstances * kNewStride, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
		if (!table)
			return;

		for (const AddrField& f : kAddrFields)
			Memory::VP::Patch<DWORD>(T4M::GetAddress(f.key) + f.fieldOfs,
			                         static_cast<DWORD>(reinterpret_cast<uintptr_t>(table)) + RemapOffset(f.vanillaOfs));
		for (const SizeField& f : kSizeFields)
		{
			if (f.size == 1)
				Memory::VP::Patch<BYTE>(T4M::GetAddress(f.key) + f.fieldOfs, static_cast<BYTE>(f.value));
			else
				Memory::VP::Patch<DWORD>(T4M::GetAddress(f.key) + f.fieldOfs, f.value);
		}

		s_tableBase    = table;
		s_tableStride  = kNewStride;
		s_tableEntries = kNewEntries;
		s_relocated    = true;
	}

	const T4::engine::HashEntry* HashTable(int inst)
	{
		return reinterpret_cast<const T4::engine::HashEntry*>(s_tableBase + inst * s_tableStride);
	}

	int StringNodes(const char* s)
	{
		const int size = static_cast<int>(T4M::mtNodeSize);
		int n = (int)(strlen(s) + 1 + 4 + size - 1) / size;   // MT_AllocIndex(len + 4), len with the NUL
		int b = 1;
		while (b < n)
			b <<= 1;
		return b;
	}

	// Free blocks of each size form a binary tree: prev / next (the first two words of a node) are children.
	void DumpMemoryTree(FILE* fh, int inst)
	{
		const unsigned short* head = reinterpret_cast<const unsigned short*>(T4M::MT_NodePtr(inst, kNodeCount) + kTreeMetaHead);
		int free = 0;
		fprintf(fh, "  memory tree : ");
		std::vector<unsigned short> stack;
		for (int b = 0; b <= kNodeBits; ++b)
		{
			int count = 0;
			stack.assign(1, head[b]);
			while (!stack.empty() && count < kNodeCount)
			{
				unsigned short node = stack.back();
				stack.pop_back();
				if (!node)
					continue;
				++count;
				const unsigned short* links = reinterpret_cast<const unsigned short*>(T4M::MT_NodePtr(inst, node));
				stack.push_back(links[0]);
				stack.push_back(links[1]);
			}
			free += count << b;
			if (count)
				fprintf(fh, "[%d]x%d ", 1 << b, count);
		}
		fprintf(fh, "\n  memory tree : %d / %d nodes free (%u-byte nodes)\n", free, kNodeCount, T4M::mtNodeSize);
	}

	const T4::engine::RefString* RefAt(int inst, unsigned int index)
	{
		return reinterpret_cast<const T4::engine::RefString*>(T4M::MT_NodePtr(inst, index));
	}

	std::string Family(const char* s)
	{
		std::string f(s);
		size_t cut = f.find_first_of("_/\\. ", 1);
		if (cut != std::string::npos)
			f.resize(cut);
		return f;
	}

	void Dump(const char* reason, const char* detail = nullptr)
	{
		SYSTEMTIME t;
		GetLocalTime(&t);
		char path[96];
		_snprintf_s(path, sizeof(path), _TRUNCATE, "t4m_sl_dump_%04d%02d%02d_%02d%02d%02d_%d.txt",
		            t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, s_dumpIndex++);
		FILE* fh = nullptr;
		if (fopen_s(&fh, path, "w") != 0 || !fh)
			return;
		fprintf(fh, "// %s\n", reason);
		if (detail)
			fprintf(fh, "// %s\n", detail);
		fprintf(fh, "// string table : %u entries per instance (%s), memory tree : %u-byte nodes, exe %s\n", s_tableEntries,
		        s_relocated ? "relocated by T4M" : "vanilla", T4M::mtNodeSize, T4M::IsGermanVersion() ? "ger" : "default");
		if (!s_tableBase)
		{
			fclose(fh);
			return;
		}
		for (int inst = 0; inst < kInstances; ++inst)
		{
			const T4::engine::HashEntry* table = HashTable(inst);
			int used = 0, nodes = 0;
			std::map<int, int> users;
			std::map<std::string, int> families;
			for (DWORD h = 1; h < s_tableEntries; ++h)
			{
				if (!(table[h].status_next & kStatMask))
					continue;
				const T4::engine::RefString* ref = RefAt(inst, table[h].u.prev);
				++used;
				nodes += StringNodes(ref->str);
				++users[ref->u.s.user];
				++families[Family(ref->str)];
			}
			fprintf(fh, "instance %d : %d / %u entries used, %d memory-tree nodes held by them\n", inst, used,
					s_tableEntries - 1, nodes);
			DumpMemoryTree(fh, inst);
			for (const auto& u : users)
				fprintf(fh, "  user 0x%02X : %d\n", u.first, u.second);
			std::vector<std::pair<int, std::string>> top;
			for (const auto& f : families)
				top.emplace_back(f.second, f.first);
			std::sort(top.rbegin(), top.rend());
			for (int i = 0; i < (int)top.size() && i < kTopFamilies; ++i)
				fprintf(fh, "  %6d  %s\n", top[i].first, top[i].second.c_str());
		}
		for (int inst = 0; inst < kInstances; ++inst)
		{
			const T4::engine::HashEntry* table = HashTable(inst);
			fprintf(fh, "\n// instance %d : refcount user string\n", inst);
			for (DWORD h = 1; h < s_tableEntries; ++h)
			{
				if (!(table[h].status_next & kStatMask))
					continue;
				const T4::engine::RefString* ref = RefAt(inst, table[h].u.prev);
				fprintf(fh, "%d\t%5u\t0x%02X\t%s\n", inst, ref->u.s.refCount, ref->u.s.user, ref->str);
			}
		}
		fclose(fh);
	}

	bool IsReturnAddress(DWORD v, uintptr_t textLo, uintptr_t textHi)
	{
		if (v < textLo + 6 || v >= textHi)
			return false;
		const BYTE* p = reinterpret_cast<const BYTE*>(v);
		return p[-5] == 0xE8 || (p[-6] == 0xFF && p[-5] == 0x15) || (p[-2] == 0xFF && (p[-1] & 0xF8) == 0xD0) ||
		       (p[-3] == 0xFF && (p[-2] & 0x38) == 0x10);
	}

	// Request size + every stack slot that looks like a return address into the exe.
	void DumpMemoryTreeError(const char* where, int numBytes, int inst, DWORD esp)
	{
		if (s_mtErrorDumped)
			return;
		s_mtErrorDumped = true;

		const BYTE* module = reinterpret_cast<const BYTE*>(GetModuleHandleA(nullptr));
		const IMAGE_NT_HEADERS* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(
			module + reinterpret_cast<const IMAGE_DOS_HEADER*>(module)->e_lfanew);
		const uintptr_t textLo = reinterpret_cast<uintptr_t>(module) + nt->OptionalHeader.BaseOfCode;
		const uintptr_t textHi = textLo + nt->OptionalHeader.SizeOfCode;

		std::string detail;
		char buf[96];
		_snprintf_s(buf, sizeof(buf), _TRUNCATE, "%s: request of %d bytes, instance %d, return addresses:", where, numBytes, inst);
		detail = buf;
		const DWORD* stack = reinterpret_cast<const DWORD*>(esp);
		int found = 0;
		for (int i = 0; i < 256 && found < 16; ++i)
		{
			if (!IsReturnAddress(stack[i], textLo, textHi))
				continue;
			_snprintf_s(buf, sizeof(buf), _TRUNCATE, " 0x%08X", stack[i]);
			detail += buf;
			++found;
		}
		Dump("failed memory allocation for script usage", detail.c_str());
	}

	void OnOverflow(SafetyHookContext&)
	{
		if (s_overflowDumped)
			return;
		s_overflowDumped = true;
		Dump("exceeded maximum number of script strings");
	}

	// MT_Error(funcName, numBytes), inst in eax — reached from MT_GetSize (request >= 64 KB).
	void OnMtError(SafetyHookContext& ctx)
	{
		const DWORD* args = reinterpret_cast<const DWORD*>(ctx.esp);
		DumpMemoryTreeError(reinterpret_cast<const char*>(args[1]), static_cast<int>(args[2]), static_cast<int>(ctx.eax), ctx.esp);
	}

	// MT_AllocIndex, no free block large enough: numBytes at [esp+0x14], inst in edi.
	void OnMtAllocFull(SafetyHookContext& ctx)
	{
		const DWORD* args = reinterpret_cast<const DWORD*>(ctx.esp);
		DumpMemoryTreeError("MT_AllocIndex", static_cast<int>(args[5]), static_cast<int>(ctx.edi), ctx.esp);
	}
}

namespace T4M
{
	// @new — `sl_dump`
	void SL_DumpStrings_f()
	{
		Dump("sl_dump");
		T4::engine::Com_Printf(0, "[T4M] script strings dumped (%u-entry table, %s; %u-byte memory-tree nodes)\n", s_tableEntries,
		                       s_relocated ? "relocated" : "vanilla", T4M::mtNodeSize);
	}
}

// Runs first in PatchT4 (after the Steam .text decryption): no hook may have copied a site yet.
void PatchT4MAM_ScriptMemory()
{
	RelocateStringTable();
	EnlargeMemoryTree();
}

void PatchT4MAM_ScriptStrings()
{
	static auto overflow_a = safetyhook::create_mid(T4M::GetAddress("SL_GetStringOfSize_full_68E0CD"), &OnOverflow);
	static auto overflow_b = safetyhook::create_mid(T4M::GetAddress("SL_GetStringOfSize_full_68E255"), &OnOverflow);
	static auto mt_error = safetyhook::create_mid(T4M::GetAddress("MT_Error"), &OnMtError);
	static auto mt_alloc_full = safetyhook::create_mid(T4M::GetAddress("MT_AllocIndex_full_68A67A"), &OnMtAllocFull);
}
