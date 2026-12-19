// ==========================================================
// T4M project
// 
// Component: clientdll
// Purpose: World at War related functions
//
// Initial author: UNKNOWN
// Started: 2015-07-08
// ==========================================================

#include "StdInc.h"
#include "T4.h"
// timeGetTime (used by T4_Reconstructed::DB_FindXAssetHeader, matches vanilla sub_48DA30).
#include "Timeapi.h"
#pragma comment(lib, "winmm.lib")

bool IsUsingVulkan;

unsigned int T4M::mtNodeSize = 12;

char* T4M::MT_NodePtr(int inst, unsigned int node)
{
	return reinterpret_cast<char*>((&T4::engine::gScrMemTreePub)[inst].mt_buffer) + node * mtNodeSize;
}
dvar_t* censored_ver;
dvar_t* loadout_preset_usa;
dvar_t* loadout_preset_rus;
dvar_t* con_external;
dvar_t* enable_scoreboard;
dvar_t* disable_intro;
dvar_t* vulkan;
// Tweak switch Mode
dvar_t* is_watching_for_switch_mode_input;
dvar_t* switch_mode_input_pressed;
// AI limit expansion
dvar_t* ai_max_actors;
dvar_t* ai_ring_watch;
dvar_t* ai_sentinel_check;
// Friendly-name overlay — health-based coloring
dvar_t* friendlyNameHealthColorAll;
dvar_t* friendlyNameHealthColorPow;
dvar_t* friendlyNameHealthColorRedAt;
dvar_t* friendlyNameHealthColor75;
dvar_t* friendlyNameHealthColor50;
dvar_t* friendlyNameHealthColor25;
dvar_t* friendlyNameHealthColor0;
// Simulated weapon sling
dvar_t* sling_enable;
dvar_t* sling_gravity;
dvar_t* sling_damping;
dvar_t* sling_stiffness;
dvar_t* sling_iterations;
dvar_t* sling_resetDist;
dvar_t* sling_collide;
dvar_t* sling_vmInertia;
dvar_t* sling_vmStiffness;
dvar_t* cg_thirdPersonShoulderRange;
dvar_t* cg_thirdPersonShoulderSide;
dvar_t* cg_thirdPersonShoulderUp;
dvar_t* watch_clock;
dvar_t* watch_beat;
dvar_t* trigger_useRadius;
dvar_t* ik_hand_enable;
dvar_t* ik_hand_rFull;
dvar_t* ik_hand_rZero;
dvar_t* ik_hand_xZero;
dvar_t* ik_hand_xFull;
dvar_t* ik_hand_slide;
dvar_t* ik_hand_tagRotX;
dvar_t* ik_hand_tagRotY;
dvar_t* ik_hand_tagRotZ;
dvar_t* turret_debug;
dvar_t* clipHide_debug;
dvar_t* clipHide_debugTest;
dvar_t* fx_drawModelsWithViewModel;


namespace T4
{
	using namespace engine;  // local convenience: unqualified engine symbols inside T4.cpp
	using namespace game;    // unqualified GSC / CG_ / *_GetMethod symbols
	using namespace dvar;
	// unqualified Dvar_* helpers
} // namespace T4

dvar_t emptydvar{};

dvar_t* Dvar_FindVars(const char* name)
{
	auto dvar = T4::Dvar_FindMalleableVar(name);
	if (dvar)
		return dvar;


	return &emptydvar;

}

namespace Dvars
{
	namespace Functions
	{
		dvar_t* Dvar_FindVar(const char* name)
		{
			return Dvar_FindVars(name);
		}
	}
}

// fucking __usercall
// @wrapper — asm usercall to sub_5EEE20
dvar_t* T4::dvar::Dvar_RegisterBool(bool value, const char* dvarName, int flags, const char* description)
{
	DWORD func = T4M::GetAddress("Dvar_RegisterBool");
	dvar_t* retv;
	__asm
	{
		push description
		push flags
		mov al, value
		mov edi, dvarName
		call func
		add esp, 8
		mov retv, eax
	}
	return retv;
}

//typedef dvar_t* (__fastcall* DvarRegisterFloatFunc)(const char* dvarName, float defaultValue, float min, float max, int flags, const char* description);
//DvarRegisterFloatFunc Dvar_RegisterFloat = (DvarRegisterFloatFunc)0x5EEF10;
// fucking __usercall -- Clippy95 ~10 years later.
// @wrapper — asm usercall to sub_5EEF10
dvar_t* T4::dvar::Dvar_RegisterFloat(const char* dvarName, float defaultValue, float min, float max, int flags, const char* description)
{

	DWORD func = T4M::GetAddress("Dvar_RegisterFloat");
	dvar_t* retv;

	__asm
	{
		movss xmm0, defaultValue
		push description
		push flags
		sub esp, 8
		fld max
		fstp dword ptr[esp + 4]
		fld min
		fstp dword ptr[esp]
		mov edi, dvarName
		call func
		add esp, 0x10
		mov retv, eax
	}

	return retv;
}

// @wrapper — sub_5EF040, usercall(x@xmm0, name@edi, y, z, w, flags, description); caller cleans 0x14. DVAR_TYPE_VEC4,
// domain [0.0, 1.0].
dvar_t* T4::dvar::Dvar_RegisterVec4(const char* dvarName, float x, float y, float z, float w, int flags, const char* description)
{
	DWORD func = T4M::GetAddress("Dvar_RegisterVec4");
	dvar_t* retv;

	__asm
	{
		movss xmm0, x
		push description
		push flags
		sub esp, 0Ch
		fld w
		fstp dword ptr[esp + 8]
		fld z
		fstp dword ptr[esp + 4]
		fld y
		fstp dword ptr[esp]
		mov edi, dvarName
		call func
		add esp, 0x14
		mov retv, eax
	}

	return retv;
}

// @wrapper — asm usercall to sub_5EF150
dvar_t* T4::dvar::Dvar_RegisterEnum(const char** valueList, int defaultIndex, const char* dvarName, int flags, const char* description)
{
	DWORD func = T4M::GetAddress("Dvar_RegisterEnum");
	dvar_t* retv;

	__asm
	{
		push description;
		push flags;
		push dvarName;
		mov eax, defaultIndex;
		mov ecx, valueList;
		call func;
		add esp, 0xC;
		mov retv, eax;
	}

	return retv;
}

// @wrapper — asm usercall to sub_6E8DA0
int R_TextWidth(const char* text, int maxChars, T4::engine::Font_s* font)
{
	int result;
	static uintptr_t textwidth_addr = T4M::GetAddress("R_TextWidth");
	__asm
	{
		push font;
		push maxChars;
		mov eax, text;
		call textwidth_addr;
		add esp, 0x8;
		mov result, eax;
	}

	return result;
}

inline float R_NormalizedTextScale(T4::engine::Font_s* font, float scale)
{
	return scale * 48.0 / (double)font->pixelHeight;
}

int __cdecl UI_TextWidth(const char* text, int maxChars, T4::engine::Font_s* font, float scale)
{
	float v4; // xmm0_4
	float actualScale; // [esp+10h] [ebp-4h]

	actualScale = R_NormalizedTextScale(font, scale);
	v4 = (float)((float)R_TextWidth(text, maxChars, font) * actualScale) + 0.5;
	return (int)(float)floor(v4);
}

// void* returns are always in eax

void __declspec(naked) T4M::DoReturn()
{
	__asm retn
}
/*
uintptr_t Dvar_RegisterInt_addr = 0x5EEEA0;
uintptr_t __declspec(naked) Dvar_RegisterInt_asm(int default_value, const char* name, int min, int max, int flags, const char* description) {

	__asm
	{
		push ebp
		mov ebp, esp
		sub esp, __LOCAL_SIZE

		push eax
		push edi

		mov eax, default_value
		mov edi, name

		push description
		push flags
		push max
		push min


		call Dvar_RegisterInt_addr


		pop edi
		pop eax

		mov esp, ebp
		pop ebp
		ret
	}
}*/

// @wrapper — asm usercall to sub_5EEEA0
dvar_t* T4::dvar::Dvar_RegisterInt(int default_value, const char* name, int mina, int max, int flags, const char* description)
{
	//return (dvar_t*)Dvar_RegisterInt_asm(default_value, name, min, max, flags, description);
	__asm pushad

	DWORD func = T4M::GetAddress("Dvar_RegisterInt");
	dvar_t* rete;
	__asm
	{
		push description
		push flags
		push max
		push mina

		mov eax, default_value
		mov edi, name

		call func
		add esp, 16
		mov rete, eax
	}
	__asm popad
	return rete;



}

//int __usercall CBuf_AddText@<eax>(int a1@<eax>, int a2@<ecx>), a1 = text, a2 = localClientNum
// @wrapper — asm usercall to sub_594200
void T4::engine::Cbuf_AddText(const char* text, int localClientNum)
{
	DWORD func = T4M::GetAddress("Cbuf_Add");

	__asm
	{
		mov eax, text
		mov ecx, localClientNum
		call func
	}
}

// @wrapper — sub_5F6D00  __usercall: edi=dest, esi=size, [esp+4]=fmt, [esp+8]=val.
// Equivalent to _snprintf(dest, size, fmt, val).
void T4::engine::Com_sprintf(char* dest, int nBytes, const char* fmt, DWORD val)
{
	const void* fn = (const void*)T4M::GetAddress("Com_sprintf");
	__asm
	{
		push esi
		push edi
		push val
		push fmt
		mov  esi, nBytes
		mov  edi, dest
		call fn
		add  esp, 8
		pop  edi
		pop  esi
	}
}

// @wrapper — asm usercall to sub_439160
double T4::game::CG_CornerDebugPrint(const char* text, float x, float y, float label_width, char* label, float* color)
{
	DWORD func = T4M::GetAddress("CG_CornerDebugPrint");
	float result;
	__asm
	{
		mov eax, text

		push color
		push label
		push label_width
		push y
		push x

		call func
		add esp, 20
		movss result, xmm0
	}
	return result;
}
// Vanilla function address

// Naked wrapper — exposes a plain cdecl signature to T4M callers
// @wrapper — naked asm to sub_5DD8A0
__declspec(naked) void T4::engine::FS_AddUserMapDir(const char* dirPath)
{
	__asm
	{
		push    edi
		mov     edi, [esp + 8]
		call    T4::engine::p_FS_AddUserMapDir
		pop     edi
		ret
	}
}

/*
============
Cmd_AddCommand
============
*/
// cmd_functions moved to cod/globals.hpp as symbol<cmd_function_s*> (key "g_cmdListHead")
void T4M::Cmd_AddCommand(const char* cmd_name, xcommand_t function)
{
	cmd_function_s* cmd;

	// fail if the command already exists
	for (cmd = *T4::cmd_functions; cmd; cmd = cmd->next)
	{
		if (!strcmp(cmd_name, cmd->name))
		{
			// allow completion-only commands to be silently doubled
			if (function != NULL)
			{
				T4::Com_Printf(0, "Cmd_AddCommand: %s already defined\n", cmd_name);
			}
			return;
		}
	}

	// use a small malloc to avoid zone fragmentation
	cmd = (cmd_function_s*)malloc(sizeof(cmd_function_s) + strlen(cmd_name) + 1);
	strcpy((char*)(cmd + 1), cmd_name);
	cmd->name = (char*)(cmd + 1);
	cmd->autoCompleteDir = NULL;
	cmd->autoCompleteExt = NULL;
	cmd->function = function;
	cmd->next = *T4::cmd_functions;
	*T4::cmd_functions = cmd;
}



void* T4M::DB_ReallocXAssetPool(XAssetType type, unsigned int size)
{
	int elSize = T4M::DB_GetXAssetTypeSize(type);
	// Pool layout is { freeHead; entries[size] } (init handlers, e.g. sub_48FE00).
	void* poolEntry = malloc(sizeof(void*) + size * elSize);
	T4::DB_XAssetPool[type] = poolEntry;
	T4::g_poolSize[type] = size;
	return poolEntry;
}

void __cdecl T4M::DB_ListAssetPool(XAssetType type, bool count_only)
{
	char* v1;
	ZoneFileEntry* v2;
	const char* v3;
	XAssetEntry* overrideAssetEntry;
	ZoneFileEntry* v5;
	const char* v6;
	char* v7;
	unsigned int nextAssetEntryIndex;
	unsigned int hash;
	unsigned int assetPoolSize;
	unsigned int assetEntryIndex;
	unsigned int assetPoolCount;
	XAssetEntry* assetEntry;
	unsigned int overrideAssetEntryIndex;
	assetPoolCount = 0;
	assetPoolSize = 0;
	unsigned int overrideCount = 0;   // entries that are extra versions of a name already counted
	v1 = T4M::DB_GetXAssetTypeName(type);

	if (!count_only)
		T4::Com_Printf(0, "[T4M] Listing assets in %s pool.\n", v1);

	for (hash = 0; hash < 0x8000; ++hash)
	{
		for (assetEntryIndex = T4::db_hashTable[hash]; assetEntryIndex; assetEntryIndex = nextAssetEntryIndex)
		{
			assetEntry = &T4::g_assetEntryPool[assetEntryIndex].entry;
			nextAssetEntryIndex = T4::g_assetEntryPool[assetEntryIndex].entry.nextHash;
			if (T4::g_assetEntryPool[assetEntryIndex].entry.asset.type == type)
			{
				++assetPoolCount;
				v2 = &T4::g_zoneFileNames[assetEntry->zoneIndex];
				v3 = T4M::DB_GetXAssetName(&assetEntry->asset);
				if (!count_only)
					T4::Com_Printf(0, "[T4M] Asset: %s FF: %s\n", v3, v2->name);
				assetPoolSize += T4M::DB_GetXAssetTypeSize(assetEntry->asset.type);
				for (overrideAssetEntryIndex = assetEntry->nextOverride;
					overrideAssetEntryIndex;
					overrideAssetEntryIndex = overrideAssetEntry->nextOverride)
				{
					overrideAssetEntry = &T4::g_assetEntryPool[overrideAssetEntryIndex].entry;
					++assetPoolCount;
					++overrideCount;   // same asset name, extra pool entry
					v5 = &T4::g_zoneFileNames[T4::g_assetEntryPool[overrideAssetEntryIndex].entry.zoneIndex];
					v6 = T4M::DB_GetXAssetName(&T4::g_assetEntryPool[overrideAssetEntryIndex].entry.asset);
					if (!count_only)
						T4::engine::Com_Printf(0, "[T4M] Asset: %s FF: %s | overriden\n", v6, v5);
					assetPoolSize += T4M::DB_GetXAssetTypeSize(overrideAssetEntry->asset.type);
				}
			}
		}
	}
	v7 = T4M::DB_GetXAssetTypeName(type);
	// Counts pool entries: a name overridden by a mod zone counts once per version, hence the split.
	T4::engine::Com_Printf(16, "[T4M] Total of %d entries in %s pool (%d unique + %d overrides), max %d, size %d\n",
		assetPoolCount, v7, assetPoolCount - overrideCount, overrideCount, T4::g_poolSize[type], assetPoolSize);
}

char* __cdecl T4M::DB_GetXAssetTypeName(int type)
{
	return T4::g_assetNames[type];
}

const char* __cdecl T4M::DB_GetXAssetName(XAsset* asset)
{
	return T4M::DB_GetXAssetHeaderName(asset->type, &asset->header);
}

const char* __cdecl T4M::DB_GetXAssetHeaderName(int type, XAssetHeader* header)
{
	int v2;
	const char* name;
	name = T4::DB_XAssetGetNameHandlers[type](header);
	return name;
}

int __cdecl T4M::DB_GetXAssetTypeSize(int type)
{
	return T4::DB_GetXAssetSizeHandler[type]();
}

bool T4M::isZombieMode() {
	return (*(dvar_t**)T4M::GetAddress("dvar_zombiemode"))->isEnabled();
}

bool T4M::Com_SessionMode_IsZombiesGame() {
	return isZombieMode();
}

#include "shellapi.h"

// from linkermod
bool T4M::IsReflectionMode()
{
	static bool hasChecked = false;
	static bool isReflectionMode = false;

	if (!hasChecked)
	{
		int argc = 0;
		LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);

		int flags = 0;
		for (int i = 0; i < argc - 1; i++)
		{
			if (wcscmp(argv[i], L"+devmap") == 0 && flags ^ 1)
			{
				flags |= 1;
			}
			else if (wcscmp(argv[i], L"r_reflectionProbeGenerate") == 0 && wcscmp(argv[i + 1], L"0") != 0 && flags ^ 2)
			{
				isReflectionMode = true;
				flags |= 2;
			}
			else if (flags == 3)
			{
				return isReflectionMode;
			}
		}
	}
	return isReflectionMode;
}

// @faithful — sub_48E3D0
void T4M::FS_BuildZonePath(char* dst, int mode, const char* mapName)
{
	const char* binaryPath = T4::Sys_BinaryPath();                       // sub_5F7F20

	switch (mode)
	{
	case 0: // stock game zone
		_snprintf(dst, 256, "%s\\zone\\%s\\%s.ff", binaryPath, *T4::language_system, mapName);
		dst[255] = '\0';
		break;

	case 1: // zone in the fs_game folder (mod)
		_snprintf(dst, 256, "%s\\%s\\%s.ff", (*T4::fs_localAppData)->current.string, (*T4::fs_game)->current.string, mapName);
		dst[255] = '\0';
		break;

	case 2: // zone usermap
	{
		char parent[64];
		const char* loadSuffix = strstr(mapName, "_load");
		if (loadSuffix)
		{
			size_t n = (size_t)(loadSuffix - mapName);     // characters before "_load"
			strncpy(parent, mapName, n);
			parent[n] = '\0';
		}
		else
		{
			strncpy(parent, mapName, 63);
			parent[63] = '\0';
		}
		_snprintf(dst, 256, "%s\\%s\\%s\\%s.ff", (*T4::fs_localAppData)->current.string, "usermaps", parent, mapName);
		dst[255] = '\0';
		break;
	}

	default:
		// mode ≥ 3: dst untouched (as vanilla)
		break;
	}
}

// @faithful — sub_48FC10
bool T4M::FS_ZoneFileExists(const char* mapName, int mode)
{
	char localPath[256];
	T4M::FS_BuildZonePath(localPath, mode, mapName); // BuildZonePath

	HANDLE h = CreateFileA(localPath,
		GENERIC_READ,
		FILE_SHARE_READ,
		nullptr,
		OPEN_EXISTING,
		0x60000000,
		nullptr);
	if (h == INVALID_HANDLE_VALUE)
		return false;

	CloseHandle(h);
	return true;
}

// ── C++ reconstructions of vanilla functions with register arguments ─────────

// @faithful — sub_5F69E0
// T4M::Q_stricmpn: case-insensitive n-char string compare.
int T4M::Q_stricmpn(const char* s1, const char* s2, int maxLen)
{
	if (maxLen <= 0) return 0;

	do
	{
		int a = (unsigned char)*s1++;
		int b = (unsigned char)*s2++;

		if (a != b)
		{
			// ASCII tolower (A-Z → a-z)
			if (a >= 'A' && a <= 'Z') a += 32;
			if (b >= 'A' && b <= 'Z') b += 32;
			if (a != b)
				return (a < b) ? -1 : 1;
		}

		if (a == 0) return 0;  // both strings terminated
	} while (--maxLen > 0);

	return 0;
}

// @modified — DB reader/writer lock, reentrant for the writer's thread: a nested DB_FindXAssetHeader under the writer
// lock would otherwise spin forever on g_dbWriterCount.
static volatile DWORD s_dbWriterOwnerTid = 0;

// @faithful — sub_48D020. Waits until readerCount == 0, then takes the writer lock.
void T4M::DB_WriterAcquire()
{
	for (;;)
	{
		// 1. Wait until no reader is active
		if (*T4::g_dbReaderCount != 0)
		{
			Sleep(0);
			continue;
		}

		// 2. Try to atomically increment the writer count
		LONG newCount = InterlockedIncrement((LONG*)(int*)T4::g_dbWriterCount);

		// 3. If we are the first writer and no reader raced in, lock acquired.
		if (newCount == 1 && *T4::g_dbReaderCount == 0)
		{
			s_dbWriterOwnerTid = ::GetCurrentThreadId();
			return;
		}

		// 4. Rollback and retry
		InterlockedDecrement((LONG*)(int*)T4::g_dbWriterCount);
		Sleep(0);
	}
}

// @faithful — sub_48D020 (release half)
void T4M::DB_WriterRelease()
{
	if (InterlockedDecrement((LONG*)(int*)T4::g_dbWriterCount) == 0)
		s_dbWriterOwnerTid = 0;
}

// @modified — sub_48D560 (reader lock acquire), reentrant for the writer owner.
void T4M::DB_ReaderAcquire()
{
	InterlockedIncrement((LONG*)(int*)T4::g_dbReaderCount);
	while (*T4::g_dbWriterCount != 0 && s_dbWriterOwnerTid != ::GetCurrentThreadId())
		Sleep(0);
}

// @faithful — sub_48D560 (reader lock release)
void T4M::DB_ReaderRelease()
{
	InterlockedDecrement((LONG*)(int*)T4::g_dbReaderCount);
}

// @faithful — sub_48D560. callback(header, pType) for each entry of a type, under the reader lock; its nextOverride
// chain too when followOverrides != 0 (a byte in vanilla).
__declspec(noinline)
void T4M::DB_EnumAssetPool(int type,
	void(__cdecl* callback)(void*, int*),
	int* pType,
	int  followOverrides)
{
	T4M::DB_ReaderAcquire();

	for (unsigned int b = 0; b < 0x8000; ++b)
	{
		unsigned short idx = T4::db_hashTable[b];
		while (idx != 0)
		{
			XAssetEntry* e = T4M::POOL_ENTRY(idx);
			if (e->asset.type == type)
			{
				callback(e->asset.header.data, pType);

				if (followOverrides != 0)
				{
					unsigned short ovIdx = e->nextOverride;
					while (ovIdx != 0)
					{
						XAssetEntry* ov = T4M::POOL_ENTRY(ovIdx);
						callback(ov->asset.header.data, pType);
						ovIdx = ov->nextOverride;
					}
				}
			}
			idx = e->nextHash;
		}
	}

	T4M::DB_ReaderRelease();
}

#include <malloc.h>   // _alloca

// sub_48D410 — 15-bit asset name hash (seed = type, multiplier 31, tolower, '\\' → '/'). Naked call to vanilla.
// TODO(@faithful rewrite): a C++ version diverged for some material names; use CRT `tolower` on movsx-signed bytes, as
// sub_7AA75E.
unsigned int T4_Reconstructed::DB_HashAssetName(int typ, const char* name)
{
	static void* fn = (void*)T4M::GetAddress("DB_HashAssetName");  // sub_48D410, variant-aware
	unsigned int result;
	__asm
	{
		mov     eax, typ;   eax = type (__usercall arg) -- 'type' is a MASM keyword, use 'typ'
		mov     ecx, name;  ecx = name (__usercall arg)
		call    fn;         vanilla — eax = bucket
		mov     result, eax;
	}
	return result;
}

// sub_48D270 — per-asset print callback of the pool dump. getName takes the address of the first stack arg as an
// XAssetHeader*.
static void __cdecl DB_PoolDumpAsset_cb(void* assetData, int* pType)
{
	const char* name = T4::DB_XAssetGetNameHandlers[*pType]((XAssetHeader*)&assetData);
	T4::Com_Printf(0, "%s\n", name);
}

// @faithful — sub_5E3FC0. Type-specific enumerator, no-op for the other types:
//   5 XMODEL    com_fileDataHashTable (0x21AB318, 1024 slots), nodes { data, next, uint8 nodeType } with nodeType == 5
//   6 MATERIAL  R_EnumMaterials     (sub_6E9C80)
//   7 TECHSET   R_EnumTechniqueSets (sub_6E9C50)
//   8 IMAGE     R_EnumImages        (sub_70FCC0)
// followOverrides is ignored, as in vanilla.
struct FileDataHashNode
{
	void* data;     // [+0] — passed to callback
	FileDataHashNode* next;     // [+4] — next in linked list
	uint8_t            nodeType; // [+8] — must equal 5 (XMODEL) to emit
};
// lazy symbol<> (was static-init reinterpret_cast); resolved at runtime
static T4::engine::symbol<FileDataHashNode*> com_fileDataHashTable{ "com_fileDataHashTable" };

static T4::engine::symbol<void(void(__cdecl*)(void*, int*))> R_EnumMaterials{ "R_EnumMaterials" };         // rg.materialHashTable[2048]   @ 0x3BF6984
static T4::engine::symbol<void(void(__cdecl*)(void*, int*))> R_EnumTechniqueSets{ "R_EnumTechniqueSets" }; // techniqueSetHashTable        @ 0x3BED87C
static T4::engine::symbol<void(void(__cdecl*)(void*, int*))> R_EnumImages{ "R_EnumImages" };               // imageGlobals.imageHashTable  @ 0x45C22D0, skips Image_IsProg

__declspec(noinline)
void T4M::DB_EnumAssetPoolB(int type,
	void(__cdecl* callback)(void*, int*),
	int* pType,
	int  /*followOverrides*/)
{
	switch (type)
	{
	case 5:
		for (int i = 0; i < 1024; ++i)
		{
			FileDataHashNode* node = com_fileDataHashTable[i];
			while (node)
			{
				if (node->nodeType == 5)
					callback(node->data, pType);
				node = node->next;
			}
		}
		break;
	case 6: R_EnumMaterials(callback);     break;
	case 7: R_EnumTechniqueSets(callback); break;
	case 8: R_EnumImages(callback);        break;
	default: break;
	}
}

// dword_1F552FC — see T4::engine::dvar_singlethreadRender; byte at +0x10 selects the enumeration path.

// @faithful — sub_48D2A0. Allocates a header from the type's pool. When it is full: releases the writer lock, prints,
// dumps every live entry (sub_48D560 or sub_5E3FC0, per dword_1F552FC), then raises a fatal error (sub_59AC50).
__declspec(noinline)
static void* DB_AllocAssetHeader(int type)
{
	void* pool = T4::engine::DB_XAssetPool[type];
	void* slot = T4::engine::DB_XAssetAllocHandlers[type](pool);

	if (slot)
		return slot;

	InterlockedDecrement((LONG*)(int*)T4::engine::g_dbWriterCount);

	T4::engine::Com_PrintError(1, "Exceeded limit of %d '%s' assets.\n",
		T4::g_poolSize[type], T4M::DB_GetXAssetTypeName(type));

	{
		const uint8_t* dvar = reinterpret_cast<const uint8_t*>(*T4::engine::dvar_singlethreadRender);
		if (dvar && dvar[0x10] != 0)
			T4M::DB_EnumAssetPool(type, DB_PoolDumpAsset_cb, &type, 1);
		else
			T4M::DB_EnumAssetPoolB(type, DB_PoolDumpAsset_cb, &type, 1);
	}

	T4::engine::Com_Error(T4::engine::ERR_DROP, "Exceeded limit of %d '%s' assets.\n",
		T4::g_poolSize[type], T4M::DB_GetXAssetTypeName(type));

	return nullptr;
}

// sub_48D3B0 — pops the head of g_freeAssetEntries and allocates its typed header.
__declspec(noinline)
XAssetEntry* T4_Reconstructed::DB_AllocXAssetEntry(int type, unsigned char zoneIndex)
{
	// 1. Pop from free list
	XAssetEntryPoolEntry* head = *T4::g_freeAssetEntries;
	if (!head)
	{
		InterlockedDecrement((LONG*)(int*)T4::g_dbWriterCount);
		T4::engine::Com_Error(T4::engine::ERR_DROP, "Could not allocate asset - increase XASSET_SIZE or XASSET_ENTRY_SIZE.\n");
		return nullptr;
	}

	// The `next` field (union) overlaps asset.type — read BEFORE writing type
	*T4::g_freeAssetEntries = head->next;

	// 2. Fill the entry
	XAssetEntry* e = &head->entry;
	e->asset.type = (XAssetType)type;
	e->asset.header.data = DB_AllocAssetHeader(type);
	e->zoneIndex = (char)zoneIndex;
	e->inuse = false;
	e->nextHash = 0;
	e->nextOverride = 0;
	return e;
}

// sub_48D760 — bucket lookup. nextOverride is not followed: the head holds the highest-priority zone's data.
__declspec(noinline)
XAssetEntry* T4_Reconstructed::DB_FindXAssetByName(int type, const char* name)
{
	unsigned int bucket = T4_Reconstructed::DB_HashAssetName(type, name);
	unsigned short idx = T4::db_hashTable[bucket];
	while (idx != 0)
	{
		XAssetEntry* e = T4M::POOL_ENTRY(idx);
		if (e->asset.type == type)
		{
			const char* n = T4M::GetName(e);
			if (T4M::Q_stricmpn(n, name, 0x7FFFFFFF) == 0)
				return e;
		}
		idx = e->nextHash;
	}
	return nullptr;
}

// sub_48D7D0 — default asset of a type (DB_XAssetDefaultNames), last node of its nextOverride chain. Returns the header.
__declspec(noinline)
void* T4_Reconstructed::DB_FindDefaultAsset(int type)
{
	const char* defName = T4::DB_XAssetDefaultNames[type];
	if (!defName) return nullptr;

	unsigned int bucket = T4_Reconstructed::DB_HashAssetName(type, defName);
	unsigned short idx = T4::db_hashTable[bucket];

	XAssetEntry* e = nullptr;
	while (idx != 0)
	{
		e = T4M::POOL_ENTRY(idx);
		if (e->asset.type == type)
		{
			const char* n = T4M::GetName(e);
			if (T4M::Q_stricmpn(n, defName, 0x7FFFFFFF) == 0)
				goto found;
		}
		idx = e->nextHash;
	}
	return nullptr;

found:
	while (e->nextOverride != 0)
		e = T4M::POOL_ENTRY(e->nextOverride);
	return e->asset.header.data;
}

// Helpers of the DB_FindXAssetHeader wait loop, called by VA. "?" = unknown semantics, side effects reproduced.
typedef void(__cdecl* fn_void_void_t)();  // shared void(void) — DB_WaitForWorkerEvent (Sys_*RecursiveLock now in T4::engine)
typedef void(__cdecl* Sys_DequeueLoadEvent_t)   (void* buf, int one);
typedef DWORD(__cdecl* Sys_GetTimeDelta_t)        ();         // timeGetTime() - g_waitStartTime (lazy-init base)
// DB_WarnMissingAsset (sub_48D980) is __usercall(eax = delta, edi = type, esi = name).
// Naked thunk below translates from our cdecl call site.

static T4::engine::symbol<void(void*, int)> Sys_DequeueLoadEvent{ "Sys_DequeueLoadEvent" };
static T4::engine::symbol<void()> DB_WaitForWorkerEvent{ "DB_WaitForWorkerEvent" };
static T4::engine::symbol<DWORD()> Sys_GetTimeDelta{ "Sys_GetTimeDelta" };

// DB_RecordMissingAsset (sub_48D460) — usercall(type@ecx, name@edx). Both are read; only runs with the missingasset dvar.
static void Call_DB_RecordMissingAsset(int typ, const char* name)
{
	static void* fn = (void*)T4M::GetAddress("DB_RecordMissingAsset");  // sub_48D460, variant-aware
	__asm
	{
		mov     ecx, typ;   ecx = type(__usercall) -- 'type' is a MASM keyword, use 'typ'
		mov     edx, name;  edx = name(__usercall) --BOTH regs required(edx garbage->va AV)
		call    fn;         vanilla
	}
}

// DB_WarnMissingAsset (sub_48D980) is __usercall(eax = delta, edi = type, esi = name). Thunk
// translates from cdecl and preserves callee-saved edi/esi around the call.
static void Call_DB_WarnMissingAsset(int delta, int typ, const char* name)
{
	static void* fn = (void*)T4M::GetAddress("DB_WarnMissingAsset");  // sub_48D980, variant-aware
	__asm
	{
		push    edi;        preserve callee-saved edi
		push    esi;        preserve callee-saved esi
		mov     eax, delta;
		mov     edi, typ;   'type' is a MASM keyword, use 'typ'
		mov     esi, name;
		call    fn;         __usercall(eax, edi, esi)
		pop     esi;        restore esi
		pop     edi;        restore edi
	}
}

// `[TLS[0] + 0x20]`: the current thread id cached by vanilla, shared with other engine code.
static DWORD* DB_TlsCachedTidSlot()
{
	DWORD tls0;
	__asm
	{
		mov     eax, fs: [0x2C] ; TEB.ThreadLocalStoragePointer
		mov     eax, [eax]; first module's TLS block
		mov     tls0, eax
	}
	return (DWORD*)(tls0 + 0x20);
}

// @faithful — sub_48DA30. Returns entry->asset.header.data, or nullptr for types 0x17 / 0x20 when the entry is missing.
// An infinite timeout really loops forever. useDefault goes through sub_48D460 when the 0x1F55288 dvar is set.
__declspec(noinline)
void* T4_Reconstructed::DB_FindXAssetHeader(int type, const char* name, bool useDefault, int timeoutMs)
{
	DWORD waitStartDelta = 0;          // var_1C
	// var_18 of sub_48DA30. sub_5FEC60 writes 24 bytes there: smaller corrupts the /GS cookie.
	char  sub5FEC60Buf[32] = { 0 };
	XAssetEntry* entry = nullptr;

loc_48DA44:
	// Reader acquire: inc reader count, then spin while writer count != 0.
	InterlockedIncrement((LONG*)(int*)T4::g_dbReaderCount);
	{
		// reentrant for writer owner
		while (*T4::g_dbWriterCount != 0 && s_dbWriterOwnerTid != ::GetCurrentThreadId())
			Sleep(0);
	}

	// Lookup
	entry = T4_Reconstructed::DB_FindXAssetByName(type, name);

	// Reader release
	InterlockedDecrement((LONG*)(int*)T4::g_dbReaderCount);

	if (entry == nullptr) goto loc_48DAC9;

	// Fast path: fully-loaded entry
	if (entry->zoneIndex != 0) goto loc_48DD4F;

	// Entry exists but zoneIndex == 0: poll the worker event once.
	{
		DWORD w = WaitForSingleObject(*T4::g_dbWorkerEvent, 0);
		int signaled = (w == 0) ? 1 : 0;     // mirrors neg/sbb/inc idiom

		if (signaled == 0)
			T4::DB_WaitForPendingLoads();  // sub_5FDBF0
		if (signaled != 0)
			goto loc_48DD4F;
	}
	// fall through

loc_48DAC9:
	{
		DWORD* tid = DB_TlsCachedTidSlot();

		if (*tid == 0)
			*tid = GetCurrentThreadId();

		if (*tid == *T4::g_dbWorkerThreadId)
			goto loc_48DD20;
	}

	if (waitStartDelta != 0)
		goto loc_48DB76;

	if (*T4::g_waitTimerStarted == 0)
	{
		*T4::g_waitStartTime = timeGetTime();
		*T4::g_waitTimerStarted = 1;
	}
	waitStartDelta = timeGetTime() - *T4::g_waitStartTime;

	{
		DWORD w = WaitForSingleObject(*T4::g_dbWorkerEvent, 0);
		int signaled = (w == 0) ? 1 : 0;

		if (signaled == 0)
			T4::DB_WaitForPendingLoads();

		// Vanilla loc_48DB4E: `test esi, esi; jnz loc_48DA44` — retry if signaled.
		if (signaled != 0)
			goto loc_48DA44;

		// Not signaled: cache current-thread-id if slot is empty.
		DWORD* tid = DB_TlsCachedTidSlot();

		if (*tid == 0)
			*tid = GetCurrentThreadId();
	}
	// fall through

loc_48DB76:
	{
		DWORD w = WaitForSingleObject(*T4::g_dbWorkerEvent, 0);
		int signaled = (w == 0) ? 1 : 0;
		if (signaled == 0) T4::DB_WaitForPendingLoads();
		// Vanilla loc_48DB9C: `test esi, esi; jnz loc_48DD20` — bail if signaled.
		if (signaled != 0) goto loc_48DD20;
	}

	if (*T4::g_dbHasLoadedZones != 0 && *T4::g_comInitDone != 0) goto loc_48DD20;

	{
		DWORD w = WaitForSingleObject(*T4::g_dbSecondaryEvent, 0);
		int signaled = (w == 0) ? 1 : 0;

		if (signaled == 0)
			T4::DB_WaitForPendingLoads();
		// Vanilla loc_48DBDB: `test esi, esi; jz loc_48DC45` — go to pump path if NOT signaled.
		if (signaled == 0)
			goto loc_48DC45;
	}

	// Secondary event signaled (loc_48DBE3): cache the TLS thread id, then branch on it.
	{
		DWORD* tid = DB_TlsCachedTidSlot();
		if (*tid == 0)
			*tid = GetCurrentThreadId();
	}

	// Vanilla loc_48DBFC:
	//   cached = [TLS[0]+0x20]
	//   if cached == ThreadId (alt):     goto loc_48DC3B (call sub_48E560)
	//   if cached == 0:                  re-fetch + cache GetCurrentThreadId
	//   if cached != dword_1FF51CC:      goto loc_48DC45
	//   if byte_3BED85D == 0:            goto loc_48DC45
	//   if dword_99724C == 0:            goto loc_48DC45
	//   else:                            fall through to loc_48DC3B
	{
		DWORD* tid = DB_TlsCachedTidSlot();
		DWORD cached = *tid;
		if (cached == *T4::g_dbAltThreadId)
			goto loc_48DC3B;

		if (cached == 0)
		{
			*tid = GetCurrentThreadId();
			cached = *tid;
		}

		if (cached != *T4::g_dbSecondaryThreadId)
			goto loc_48DC45;

		if (*T4::g_dbFlag3BED85D == 0)
			goto loc_48DC45;

		if (*T4::g_dbPtr99724C == 0)
			goto loc_48DC45;
	}

loc_48DC3B:
	T4::DB_CheckPendingComplete();   // sub_48E560
	goto loc_48DCDF;

loc_48DC45:
	{
		DWORD* tid = DB_TlsCachedTidSlot();
		if (*tid == 0) *tid = GetCurrentThreadId();
	}

	{
		// If the DB worker is currently paused (flag==1), temporarily unpause
		// it, pump, and re-pause at the end.
		int needRepause = (*T4::g_dbWorkerPausedFlag == 1) ? 1 : 0;
		if (needRepause)
		{
			// Vanilla order: clear flag first, then SetEvent
			*T4::g_dbWorkerPausedFlag = 0;
			SetEvent(*T4::g_dbPauseEventHandle);
		}

		int lockCtx = T4::engine::Sys_LeaveRecursiveLock();
		T4::Sys_SyncDatabase();                     // sub_6F6CE0
		Sys_DequeueLoadEvent(sub5FEC60Buf, 1);
		DB_WaitForWorkerEvent();
		Sleep(0);
		T4::Sys_WakeDatabase();                     // sub_6F6D60
		if (lockCtx != 0) T4::engine::Sys_EnterRecursiveLock();

		if (needRepause)
		{
			// Vanilla order: set flag first, then ResetEvent
			*T4::g_dbWorkerPausedFlag = 1;
			ResetEvent(*T4::g_dbPauseEventHandle);
		}
	}
	// fall through

loc_48DCDF:
	if (timeoutMs == (int)0xFFFFFFFF) goto loc_48DA44;   // infinite → retry forever

	if (*T4::g_waitTimerStarted == 0)
	{
		*T4::g_waitStartTime = timeGetTime();
		*T4::g_waitTimerStarted = 1;
	}
	{
		DWORD elapsed = timeGetTime() - *T4::g_waitStartTime - waitStartDelta;

		if ((int)elapsed < timeoutMs)
			goto loc_48DA44;
	}
	// fall through to timeout bailout

loc_48DD20:
	if (entry != nullptr) goto loc_48DD4F;

	// Take writer lock and re-search. If still missing → synthesize default.
	T4M::DB_WriterAcquire();
	entry = T4_Reconstructed::DB_FindXAssetByName(type, name);

	if (entry == nullptr)
		goto loc_48DDB0;

	InterlockedDecrement((LONG*)(int*)T4::g_dbWriterCount);
	// fall through

loc_48DD4F:
	entry->inuse = true;
	if (waitStartDelta != 0)
	{
		if (*T4::g_waitTimerStarted == 0)
		{
			*T4::g_waitStartTime = timeGetTime();
			*T4::g_waitTimerStarted = 1;
		}
		DWORD waited = timeGetTime() - *T4::g_waitStartTime - waitStartDelta;
		T4::Com_Printf(0x0A, "Waited %i msec for asset '%s' of type '%s'\n",
			(int)waited, name, T4M::DB_GetXAssetTypeName(type));
	}
	return entry->asset.header.data;

loc_48DDB0:
	// Under writer lock. Optional alt-default via sub_48D460 when the
	// 0x1F55288 dvar is set.
	{
		bool useAlt = useDefault;
		if (useAlt)
		{
			// [edx+0x10] = dvar->current (first byte) — vanilla: cmp byte ptr [edx+0x10], 0
			const uint8_t* dvar = reinterpret_cast<const uint8_t*>(*T4::engine::developer);
			useAlt = dvar && dvar[0x10] != 0;
		}
		if (useAlt) 
			Call_DB_RecordMissingAsset(type, name);
	}

	if (waitStartDelta != 0 && useDefault)
	{
		DWORD waited = Sys_GetTimeDelta() - waitStartDelta;
		Call_DB_WarnMissingAsset((int)waited, type, name);
	}

	if (type == 0x17 || type == 0x20)
	{
		InterlockedDecrement((LONG*)(int*)T4::g_dbWriterCount);
		return nullptr;
	}

	entry = T4_Reconstructed::DB_LinkXAssetEntry(type, name);
	InterlockedDecrement((LONG*)(int*)T4::g_dbWriterCount);

	if (!entry) return nullptr;
	return entry->asset.header.data;
}

// T4M::Sys_MemCpyFix — detour of vanilla sub_7AFFC0 (optimised memmove, installed in
// PatchT4_PreLoad). Called unconditionally even when defaultHdr==NULL.

// @faithful — sub_48D860. usercall(type@eax, name@stack) in vanilla, cdecl here. New entry holding the type's default
// asset, inserted at the head of its bucket. A missing default raises a fatal error, then falls through (loc_48D8BD).
// type 9 quirk: the dword at header.data+8 is zeroed first, then +4.
__declspec(noinline)
T4::engine::XAssetEntry* T4_Reconstructed::DB_LinkXAssetEntry(int type, const char* name)
{
	// Com_Printf(0, "T4M Link[%d] %s ...\n", type, name ? name : "<null>");

	// 1. Find default; on miss release writer lock and report via sub_59AC50
	void* defaultHdr = T4_Reconstructed::DB_FindDefaultAsset(type);
	if (!defaultHdr)
	{
		InterlockedDecrement((LONG*)(int*)T4::g_dbWriterCount);
		if (type == 0xB || type == 0xC)
		{
			T4::engine::Com_Error(T4::engine::ERR_DROP,
				"Couldn't find the bsp for this map.  "
				"Please build the fast file associated with %s and try again.",
				name);
		}
		else
		{
			T4::engine::Com_Error(T4::engine::ERR_DROP,
				"Could not load default asset '%s' for asset type '%s'.\n"
				"Tried to load asset '%s'.",
				T4::DB_XAssetDefaultNames[type],
				T4M::DB_GetXAssetTypeName(type),
				name);
		}
	}

	// 2. Increment asset ref-count; allocate entry (zoneIndex=0 = permanent zone)
	*T4::g_assetRefCount += 1;
	T4::engine::XAssetEntry* entry = T4_Reconstructed::DB_AllocXAssetEntry(type, 0);

	// 3. Copy the default data, unconditionally. `src` is the defaultHdr value, not &defaultHdr.
	T4M::Sys_MemCpyFix(entry->asset.header.data, (void**)defaultHdr, (int)T4M::GetSize(type));

	// 4. Type-9 (LIGHTDEF) quirk: zero offset+8 first, then offset+4 (ASM order)
	if (type == 9)
	{
		uint32_t* hdr = reinterpret_cast<uint32_t*>(entry->asset.header.data);
		hdr[2] = 0;
		hdr[1] = 0;
	}

	// 5. Hash-insert at HEAD of bucket
	unsigned int   bucket = T4_Reconstructed::DB_HashAssetName(type, name);
	unsigned short newIdx = T4M::POOL_INDEX(entry);
	entry->nextHash = T4::db_hashTable[bucket];
	T4::db_hashTable[bucket] = newIdx;

	// 6. Intern the name, call the setName handler (with NULL when StringTable_Find returns 0, as vanilla).
	int nameLen = static_cast<int>(strlen(name)) + 1;
	int stringIdx = T4::engine::SL_GetStringOfSize(T4::engine::SCRIPTINSTANCE_SERVER, name, 4, nameLen);
	const char* stringAddr = nullptr;
	if (stringIdx != 0)
		stringAddr = T4M::MT_NodePtr(T4::engine::SCRIPTINSTANCE_SERVER, stringIdx) + 4;
	T4::DB_XAssetSetNameHandlers[entry->asset.type](&entry->asset.header, stringAddr);

	// 7. Mark inuse; return entry
	entry->inuse = true;
	// Com_Printf(0, "T4M Link[%d] %s OK\n", type, name ? name : "<null>");
	return entry;
}

// loc_48F4C3 (inside sub_48F340) — the first nextOverride node replaces the bucket head: header and zoneIndex copied,
// override unchained, its data freed, its entry returned to g_freeAssetEntries.
__declspec(noinline)
void T4_Reconstructed::DB_PromoteOverride(XAssetEntry* main, XAssetEntry* override)
{
	int type = main->asset.type;

	// 1. Custom promoter: promoter(MAIN, OVERRIDE, isPermZone) — loc_48F4C3
	T4::DB_XAssetOverridePromoter_t promoter = T4::DB_XAssetOverridePromoters[type];
	if (promoter)
	{
		bool isPermZone = (main->zoneIndex == 0);
		promoter(main->asset.header.data, override->asset.header.data, isPermZone);
	}

	// 2. Copy header override → main
	int size = T4M::GetSize(type);
	memcpy(main->asset.header.data, override->asset.header.data, static_cast<size_t>(size));

	// 3. Copy metadata + unchain override
	main->zoneIndex = override->zoneIndex;
	main->nextOverride = override->nextOverride;

	// 4. Free the override's typed data
	void* pool = T4::DB_XAssetPool[type];
	T4::DB_XAssetFreeHandlers[type](pool, override->asset.header.data);

	// 5. Return the override entry to the free-list
	T4::engine::XAssetEntryPoolEntry* ovPE = reinterpret_cast<T4::engine::XAssetEntryPoolEntry*>(override);
	ovPE->next = *T4::g_freeAssetEntries;
	*T4::g_freeAssetEntries = ovPE;
}

// @faithful — sub_48D720, fastcall(entry@ecx) in vanilla, cdecl here (its only caller is reconstructed too).
//   g_syncValue != 0: links the entry at once (copyData = 1).
//   g_syncValue == 0: queued in g_copyInfo (max 0xC00), drained by DB_FlushCopyInfoQueue.
__declspec(noinline)
void T4_Reconstructed::DB_PushCopyInfo(T4::engine::XAssetEntry* entry)
{
	// Branch 1: sync-load — link now, copyData = 1.
	if (*T4::g_syncValue != 0)
	{
		T4_Reconstructed::DB_LinkXAssetEntryOverrideAware(entry, 1);
		return;
	}

	// Branch 2: async — enqueue for deferred processing.
	int count = *T4::g_copyInfoCount;
	if (count >= 0xC00)
	{
		// Vanilla: push "g_copyInfo exceeded" string, call sub_5FE8C0 (noreturn).
		// Com_Error is the engine's noreturn fatal path and matches sub_5FE8C0's role.
		T4::Com_Error(T4::engine::ERR_DROP, "g_copyInfo exceeded");
	}
	T4::g_copyInfo[count] = entry;
	*T4::g_copyInfoCount = count + 1;
}

// sub_48DFF0 — called for every asset of a loading zone. Arbitrates by allocFlags priority:
//   pNew >= pOld: the new data goes to the bucket head, the old entry to its nextOverride chain;
//   pNew <  pOld: the new entry goes into that chain, in descending priority.
// The head always holds the data of the max-priority zone.
__declspec(noinline)
T4::engine::XAssetEntry* T4_Reconstructed::DB_LinkXAssetEntryOverrideAware(T4::engine::XAssetEntry* newEntry, int copyData)
{

	int type = newEntry->asset.type;
	/*
	// Guard: catch corrupted entries before the name handler dereferences header.data
	if ((unsigned)type >= ASSET_TYPE_MAX || (uintptr_t)newEntry->asset.header.data < 0x1000)
	{
		Com_Printf(0, "[T4M] CORRUPT ENTRY: newEntry=%p type=%d header.data=%p copyData=%d\n",
			newEntry, type, newEntry->asset.header.data, copyData);
		__debugbreak();
		return newEntry;
	}
	*/
	// --- 1. Read name, detect ',' soft-override prefix ---
	const char* name = T4::DB_XAssetGetNameHandlers[type](&newEntry->asset.header);
	bool softOverride = (name[0] == ',');
	if (softOverride) name = name + 1;

	//Com_Printf(0, "[T4M] - Link Asset Entry Override Aware, type %d name %s copyData %d", (int)type, name, copyData);

	// --- 2. Look up an existing entry in the bucket (same name & type) ---
	unsigned int bucket = T4_Reconstructed::DB_HashAssetName(type, name);
	unsigned short idx = T4::db_hashTable[bucket];
	XAssetEntry* existing = nullptr;
	while (idx != 0)
	{
		XAssetEntry* e = T4M::POOL_ENTRY(idx);
		if (e->asset.type == type)
		{
			const char* n = T4::DB_XAssetGetNameHandlers[type](&e->asset.header);
			if (T4M::Q_stricmpn(n, name, 0x7FFFFFFF) == 0) { existing = e; break; }
		}
		idx = e->nextHash;
	}

	// BRANCH A — copyData == 0, ',name' prefix: no-op if it exists, else DB_LinkXAssetEntry
	if (copyData == 0 && softOverride)
	{
		if (existing) return existing;
		return T4_Reconstructed::DB_LinkXAssetEntry(type, name);
	}

	// BRANCH B — copyData == 0, no prefix: fresh entry + copied data (loc_48E0C2), newEntry is discarded
	XAssetEntry* entry = newEntry;  // default: newEntry (copyData != 0 case)
	if (copyData == 0)
	{
		// zoneIndex = dword_987084 (loading zone), as vanilla: newEntry's own is garbage (stack local of sub_48E300).
		//XAssetEntry* fresh = T4_Reconstructed::DB_AllocXAssetEntry(type, (unsigned char)*g_currentZoneIndex);

		XAssetEntry* fresh = T4_Reconstructed::DB_AllocXAssetEntry(type, (unsigned char)*T4::g_currentZoneIndex);
		int size = T4M::GetSize(type);
		memcpy(fresh->asset.header.data, newEntry->asset.header.data, static_cast<size_t>(size));
		// getName(fresh->header) must hash to the bucket fresh is inserted in: the zone data may carry a comma-prefixed name.
		//if (softOverride)
		//	DB_XAssetSetNameHandlers[type](&fresh->asset.header, name);
		entry = fresh;
	}

	// COMMON — loc_48E101: insert if !existing, else arbitrate
	if (!existing)
	{
		entry->nextHash = T4::db_hashTable[bucket];
		T4::db_hashTable[bucket] = T4M::POOL_INDEX(entry);
		return entry;
	}

	// existing != NULL; entry = newEntry (copyData != 0) or fresh (copyData == 0).
	newEntry = entry;

	// BRANCH C — existing present

	// ----- C.0 — existing is in zone 0, the permanent zone (loc_48E1FB) -----
	// Replace + free newEntry, no nextOverride chaining. newEntry's typed header must be freed, or ghost entries fill the
	// per-type pools.
	if (existing->zoneIndex == 0)
	{
		// copyData==0: discard newEntry (fresh alloc) and return existing unchanged
		// (ASM loc_48E1FB: cmp [ebp+arg_4], 0 / jz loc_48E2E4)
		if (copyData == 0)
		{
			T4_Reconstructed::DB_PushCopyInfo(newEntry);
			return existing;
		}

		// g_assetRefCount--
		*T4::g_assetRefCount -= 1;

		// inuse dispatch
		if (existing->inuse)
		{
			*T4::g_inuseEntry = existing;
			*T4::g_inuseHeader = &existing->asset.header;
			T4::DB_InUseHandlerDispatch();
		}

		// Emulate sub_48D6D0: promoter + memcpy + zoneIndex transfer
		int type0 = existing->asset.type;
		T4::DB_XAssetOverridePromoter_t promoterZ = T4::DB_XAssetOverridePromoters[type0];
		if (promoterZ)
		{
			// isPerm = (existing->zoneIndex == 0) which is TRUE in this branch
			promoterZ(existing->asset.header.data, newEntry->asset.header.data, /*isPerm=*/true);
		}
		int sizeZ = T4M::GetSize(type0);
		memcpy(existing->asset.header.data, newEntry->asset.header.data, static_cast<size_t>(sizeZ));
		existing->zoneIndex = newEntry->zoneIndex;

		// Free newEntry's typed header
		void* poolZ = T4::DB_XAssetPool[newEntry->asset.type];
		T4::DB_XAssetFreeHandlers[newEntry->asset.type](poolZ, newEntry->asset.header.data);

		// Return newEntry entry to the free list
		XAssetEntryPoolEntry* pe = reinterpret_cast<XAssetEntryPoolEntry*>(newEntry);
		pe->next = *T4::g_freeAssetEntries;
		*T4::g_freeAssetEntries = pe;

		return existing;
	}

	// "Attempting to override" warning — vanilla behavior: only fires when
	// the asset has NO default name AND type is not 0x10 / 0x20.
	// (ASM loc_48E131: cmp [defaultName], 0 / jnz skip — skips the normal case)
	{
		const char* defName = T4::engine::DB_XAssetDefaultNames[type];
		bool hasEmptyDefault = (!defName || defName[0] == '\0');
		if (hasEmptyDefault && type != 0x20 && type != 0x10)
		{
			InterlockedDecrement((LONG*)(int*)T4::g_dbWriterCount);
			T4::engine::Com_Error(T4::engine::ERR_DROP,
				"Attempting to override asset '%s' from '%s' with '%s'",
				name,
				T4::g_zoneFileNames[existing->zoneIndex].name,
				T4::g_zoneFileNames[newEntry->zoneIndex].name);
		}
	}

	int pNew = T4M::ZonePriority(newEntry->zoneIndex);
	int pOld = T4M::ZonePriority(existing->zoneIndex);

	// ----- C.1 — NEW LOSES: insertion into the nextOverride chain -----
	if (pNew < pOld)
	{
	//	T4::engine::Com_PrintfChannel(0, "[T4M] - Override uncessful for asset %s. Old priority one %d from zone %s => new priority one %d, from zone %s\n", 
		//	name, pOld, T4::g_zoneFileNames[existing->zoneIndex].name, pNew, T4::g_zoneFileNames[newEntry->zoneIndex].name);

		// Insertion point: walk down while the current node's zone has a higher priority than pNew.
		unsigned short* link = &existing->nextOverride;
		while (*link != 0)
		{
			XAssetEntry* cur = T4M::POOL_ENTRY(*link);
			int pCur = T4M::ZonePriority(cur->zoneIndex);
			if (pNew >= pCur) break;
			link = &cur->nextOverride;
		}
		newEntry->nextOverride = *link;
		*link = T4M::POOL_INDEX(newEntry);
		return existing;
	}

	// ----- C.2 — NEW WINS: swap the data, chain existing as an override (loc_48E25A + sub_48D6D0) -----
	// The promoter moves the GPU state between the two (materials, images, techsets): skipping it deadlocks rendering.

	// 1. copyData==0: discard newEntry (fresh alloc) and return existing unchanged
	// (ASM loc_48E25A: cmp [ebp+arg_4], 0 / jz loc_48E2E4)

	 // T4::engine::Com_Printf(0, "[T4M] - Override succesful for asset %s. Old priority one %d from zone %s <= new priority one %d, from zone %s\n",
	// name, pOld, g_zoneFileNames[existing->zoneIndex].name, pNew, g_zoneFileNames[newEntry->zoneIndex].name);

	if (copyData == 0)
	{
		DB_PushCopyInfo(newEntry);
		return existing;
	}

	// 2. InUse dispatch
	if (existing->inuse)
	{
		*T4::g_inuseEntry = existing;
		*T4::g_inuseHeader = &existing->asset.header;
		T4::DB_InUseHandlerDispatch();
	}

	// 3. Swap nextOverride
	newEntry->nextOverride = existing->nextOverride;
	existing->nextOverride = T4M::POOL_INDEX(newEntry);

	// 4+5. Save existing's data
	int size = T4M::GetSize(type);
	void* tmp = _alloca(static_cast<size_t>(size));
	memcpy(tmp, existing->asset.header.data, static_cast<size_t>(size));

	// 6. Save existing's zoneIndex
	unsigned char savedExistingZone = existing->zoneIndex;

	// 7a. Call promoter BEFORE data overwrite (existing still has old data)
	T4::DB_XAssetOverridePromoter_t promoter = T4::DB_XAssetOverridePromoters[type];
	if (promoter)
	{
		bool isPermZone = (existing->zoneIndex == 0);
		promoter(existing->asset.header.data, newEntry->asset.header.data, isPermZone);
	}

	// 7b. Copy new's data into existing
	memcpy(existing->asset.header.data, newEntry->asset.header.data, static_cast<size_t>(size));

	// 7c. existing->zoneIndex = newEntry->zoneIndex
	existing->zoneIndex = newEntry->zoneIndex;

	// 8. Copy saved existing data into newEntry (newEntry becomes the losing override)
	memcpy(newEntry->asset.header.data, tmp, static_cast<size_t>(size));

	// 9. newEntry->zoneIndex = saved existing zone
	newEntry->zoneIndex = savedExistingZone;

	// NOTE: vanilla does NOT swap the inuse flag — we leave it out too.
	return existing;
}

// Helpers of DB_FlushCopyInfoQueue (sub_48E560), called by VA. "?" = semantics not fully understood.

// DB flush/sync engine fns + g_renderSyncRecursion → symbol<> in cod/db.hpp.

// Inline sub_6F6E90: unwinds the recursion counter through Sys_WakeDatabase, returns the original depth.
static int DB_DrainRenderSyncRecursion()
{
	int saved = *T4::engine::g_renderSyncRecursion;
	while (*T4::engine::g_renderSyncRecursion != 0)
		T4::Sys_WakeDatabase();       // sub_6F6D60
	return saved;
}

// DB_RestoreRenderSyncRecursion — inline reconstruction of sub_6F6E70
// (__usercall eax=count). Re-walks `count` sync steps via Sys_SyncDatabase.
static void DB_RestoreRenderSyncRecursion(int count)
{
	for (int i = 0; i < count; ++i)
		T4::Sys_SyncDatabase();       // sub_6F6CE0
}

// Inline sub_5A33C0: cached TLS thread id == *g_dbAltThreadId (0x1FF51C8).
static bool DB_CurrentThreadIsAltDb()
{
	DWORD* tid = DB_TlsCachedTidSlot();
	if (*tid == 0) *tid = GetCurrentThreadId();
	return *tid == *T4::g_dbAltThreadId;
}

// @faithful — sub_48E560. Drains the queue filled by DB_PushCopyInfo. Not named DB_CheckPendingComplete: extern "C"
// collision with the T4::engine symbol.
//   1. g_dbWorkerEvent signaled: consume it and return, the next caller drains.
//   2. Empty queue: DB_SyncAssets, SetEvent, return.
//   3. On the "alt" DB thread, unwind the render-sync recursion (sub_6F6E90); bail out if the queue got drained.
//   4. sub_48F980, then the writer lock.
//   5. DB_LinkXAssetEntryOverrideAware(entry, copyData=1) for each entry, count reset.
//   6. Writer lock released, sub_7126C0, sub_48FB00.
//   7. Still on the alt thread: replay Sys_SyncDatabase to restore the depth.
//   8. SetEvent(g_dbWorkerEvent).
__declspec(noinline)
void T4_Reconstructed::DB_FlushCopyInfoQueue()
{
	// ----- Step 1 — gate on the worker event (auto-reset, 0 ms poll). -----
	DWORD w = WaitForSingleObject(*T4::g_dbWorkerEvent, 0);
	int signaled = (w == 0) ? 1 : 0;            // neg/sbb/inc idiom
	if (signaled == 0)
		T4::DB_WaitForPendingLoads();                // sub_5FDBF0
	if (signaled != 0)
		return;                                  // skip-token path (loc_48E699)

	// ----- Step 2 — empty queue: mark dirty, sync, re-signal, return. -----
	if (*T4::g_copyInfoCount == 0)
	{
		*T4::g_assetsDirty = true;
		T4::DB_SyncAssets();                         // sub_41D3A0
		SetEvent(*T4::g_dbWorkerEvent);
		return;
	}

	// ----- Step 3 — if alt DB thread, drain render-sync recursion. ------
	int savedRecursion = 0;
	if (DB_CurrentThreadIsAltDb())               // sub_5A33C0
	{
		(*T4::g_dbPtr99724C) += 1;
		savedRecursion = DB_DrainRenderSyncRecursion();  // sub_6F6E90
		(*T4::g_dbPtr99724C) -= 1;

		// Drained by another caller during the unwind: restore the counter and exit, without SetEvent (as vanilla).
		if (*T4::g_copyInfoCount == 0)
		{
			DB_RestoreRenderSyncRecursion(savedRecursion);  // sub_6F6E70
			return;
		}
	}

	// ----- Step 4 — enter the update-critical region. -------------------
	T4::engine::DB_PreFlushClearScene();
	T4M::DB_WriterAcquire();                     // sub_48D020 (esi=g_dbReaderCount)

	// ----- Step 5 — drain the queue. ------------------------------------
	int n = *T4::g_copyInfoCount;
	for (int i = 0; i < n; ++i)
	{
		T4_Reconstructed::DB_LinkXAssetEntryOverrideAware(T4::g_copyInfo[i], /*copyData=*/1);
	}
	*T4::g_copyInfoCount = 0;

	// ----- Step 6 — release writer lock + post-flush plumbing. ----------
	T4M::DB_WriterRelease();                     // InterlockedDecrement g_dbWriterCount
	*T4::g_assetsDirty = true;
	T4::engine::DB_NotifyRendererAssetChange();
	T4::engine::DB_PostFlushBeginRegistration();

	// ----- Step 7 — the TLS id is re-read: sub_48FB00 may have cached it. -----
	{
		DWORD* tid = DB_TlsCachedTidSlot();
		if (*tid == 0) *tid = GetCurrentThreadId();
		if (*tid == *T4::g_dbAltThreadId && savedRecursion != 0)
		{
			for (int i = 0; i < savedRecursion; ++i)
				T4::Sys_SyncDatabase();              // sub_6F6CE0
		}
	}

	// ----- Step 8 — hand the token to the next caller. ------------------
	SetEvent(*T4::g_dbWorkerEvent);
}

// sub_48F340 — for each entry of the 0x8000 buckets whose zoneIndex matches zoneToUnload:
//   A.1 — inuse && copyDefaults → in-use handler
//   A.2 — DB_XAssetUnloadHandlers[type](header) [frees GPU state]
//   A.3 — nextOverride != 0 → PROMOTE (loc_48F4C3)
//   A.4 — otherwise: copyDefaults=false → free + remove from bucket, true → rebind to the default asset
//   B   — overrides of the same chain that belong to the zone are cleaned too.
__declspec(noinline)
void T4_Reconstructed::DB_UnloadZoneAssets(int zoneToUnload, bool copyDefaults)
{
	T4::Com_Printf(0x10,
		"[T4M] T4_Reconstructed::DB_UnloadZoneAssets(zone=%d, copyDefaults=%d)\n",
		zoneToUnload, copyDefaults ? 1 : 0);

	for (int bucket = 0; bucket < 0x8000; ++bucket)
	{
		unsigned short* prev = &T4::db_hashTable[bucket];
		while (*prev != 0)
		{
			XAssetEntry* e = T4M::POOL_ENTRY(*prev);

			// --- Not our zone: walk down the nextHash chain ---
			if (e->zoneIndex != zoneToUnload)
			{
				// First clean up any overrides of this HEAD that
				// belong to the zone being unloaded.
				unsigned short* ovPrev = &e->nextOverride;
				while (*ovPrev != 0)
				{
					XAssetEntry* ov = T4M::POOL_ENTRY(*ovPrev);
					if (ov->zoneIndex == zoneToUnload)
					{
						auto u = T4::DB_XAssetUnloadHandlers[ov->asset.type];

						if (u)
							u(ov->asset.header.data);

						*ovPrev = ov->nextOverride;

						void* pool = T4::DB_XAssetPool[ov->asset.type];
						T4::DB_XAssetFreeHandlers[ov->asset.type](pool, ov->asset.header.data);

						XAssetEntryPoolEntry* ovPE = reinterpret_cast<XAssetEntryPoolEntry*>(ov);
						ovPE->next = *T4::g_freeAssetEntries;
						*T4::g_freeAssetEntries = ovPE;
					}
					else
					{
						ovPrev = &ov->nextOverride;
					}
				}
				prev = &e->nextHash;
				continue;
			}

			// ======= This entry belongs to the zone being unloaded =======
			int type = e->asset.type;

			// A.1 — inuse dispatch
			if (e->inuse && copyDefaults)
			{
				*T4::g_inuseEntry = e;
				*T4::g_inuseHeader = &e->asset.header;
				T4::DB_InUseHandlerDispatch();
			}

			// A.2 — unload GPU handler
			auto u = T4::DB_XAssetUnloadHandlers[type];

			if (u)
				u(e->asset.header.data);

			// A.3 — Promote an override if the chain is non-empty
			if (e->nextOverride != 0)
			{
				T4::engine::XAssetEntry* ov = T4M::POOL_ENTRY(e->nextOverride);
				T4_Reconstructed::DB_PromoteOverride(e, ov);
				prev = &e->nextHash;
				continue;
			}

			// A.4.a — No override + copyDefaults=false: plain free
			if (!copyDefaults)
			{
				*prev = e->nextHash;
				void* pool = T4::DB_XAssetPool[type];
				T4::DB_XAssetFreeHandlers[type](pool, e->asset.header.data);

				T4::engine::XAssetEntryPoolEntry* pe = reinterpret_cast<T4::engine::XAssetEntryPoolEntry*>(e);
				pe->next = *T4::g_freeAssetEntries;
				*T4::g_freeAssetEntries = pe;
				// *prev was updated: do not advance
				continue;
			}

			// A.4.b — No override + copyDefaults=true: rebind default
			{
				void* defHdr = T4_Reconstructed::DB_FindDefaultAsset(type);
				if (!defHdr)
				{
					// No default available: fully remove
					*prev = e->nextHash;
					void* pool = T4::DB_XAssetPool[type];
					T4::DB_XAssetFreeHandlers[type](pool, e->asset.header.data);

					T4::engine::XAssetEntryPoolEntry* pe = reinterpret_cast<T4::engine::XAssetEntryPoolEntry*>(e);
					pe->next = *T4::g_freeAssetEntries;
					*T4::g_freeAssetEntries = pe;

					const char* defName = T4::DB_XAssetDefaultNames[type];
					if (defName && defName[0] != '\0')
					{
						T4::Com_Printf(1,
							"[T4M] No default asset for type %s during unload\n",
							T4M::DB_GetXAssetTypeName(type));
					}
					continue;
				}

				// Default found: copy it, then restore the name (loc_48F475). Without setName the entry keeps the default's name in the
				// original bucket and the lookup hangs in sub_48E370.
				const char* savedName = T4::DB_XAssetGetNameHandlers[type](&e->asset.header);
				*T4::g_assetRefCount += 1;
				e->zoneIndex = 0;

				int size = T4M::GetSize(type);
				memcpy(e->asset.header.data, defHdr, static_cast<size_t>(size));

				T4::DB_XAssetSetNameHandlers[type](&e->asset.header, savedName);

				prev = &e->nextHash;
			}
		}
	}

	T4::Com_Printf(0x10, "[T4M] T4_Reconstructed::DB_UnloadZoneAssets(zone=%d) done\n", zoneToUnload);
}