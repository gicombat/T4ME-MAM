#include "StdInc.h"
#include "T4.h"
#include "MemoryMgr.h"
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <cstdlib>

// Cinematic loading-movie selection + path resolution. Two detours:
//   - CL_MapLoading_CalcMovieToPlay (sub_6410F0): interprets video/cin_levels.txt, mapname -> .bik name.
//   - R_Cinematic_BinkOpen (sub_6EB5C0): builds the .bik path (bik/<n>.bik in a fastfile, else <cwd>\main\video,
//     then <cwd>\raw\video) and calls the vanilla R_Cinematic_BinkOpenPath (sub_6EB3B0).

using namespace T4::engine;

// VM opcode table (CoD4 s_movieToPlayScriptOpInfo): { op, opName, inValues, outValues }. opName == nullptr → LITERAL.
namespace
{
	struct MovieToPlayScriptOpInfo
	{
		MovieToPlayScriptOp op;
		const char*         opName;
		unsigned int        inValues;
		unsigned int        outValues;
	};

	const MovieToPlayScriptOpInfo s_movieToPlayScriptOpInfo[18] =
	{
		{ MTPSOP_PLUS,       "+",          2u, 1u },
		{ MTPSOP_MINUS,      "-",          2u, 1u },
		{ MTPSOP_MUL,        "*",          2u, 1u },
		{ MTPSOP_GT,         ">",          2u, 1u },
		{ MTPSOP_LT,         "<",          2u, 1u },
		{ MTPSOP_EQ,         "==",         2u, 1u },
		{ MTPSOP_STRCMP,     "strcmp",     2u, 1u },
		{ MTPSOP_STRCAT,     "strcat",     2u, 1u },
		{ MTPSOP_NOT,        "!",          1u, 1u },
		{ MTPSOP_DUP,        "dup",        1u, 2u },
		{ MTPSOP_DROP,       "drop",       1u, 0u },
		{ MTPSOP_SWAP,       "swap",       2u, 2u },
		{ MTPSOP_GETDVAR,    "getdvar",    1u, 1u },
		{ MTPSOP_GETMAPNAME, "getmapname", 0u, 1u },
		{ MTPSOP_IF,         "if",         1u, 0u },
		{ MTPSOP_THEN,       "then",       0u, 0u },
		{ MTPSOP_PLAY,       "play",       1u, 0u },
		{ MTPSOP_LITERAL,    nullptr,      0u, 1u },
	};

	// I_strncpyz (vanilla sub_7AA9C0): always NUL-terminates.
	void I_strncpyz(char* dst, const char* src, int destSize)
	{
		if (destSize <= 0)
			return;
		strncpy(dst, src, destSize - 1);
		dst[destSize - 1] = 0;
	}

	// Sys_Cwd (sub_7AE02B): working directory of the process (loose .bik: <cwd>\main\video\...).
	char* Sys_Cwd()
	{
		static char s_cwd[256];
		GetCurrentDirectoryA(static_cast<DWORD>(sizeof(s_cwd)), s_cwd);
		return s_cwd;
	}

	// ── Engine helpers called by VA ──
	symbol<void(const char*)>        Com_BeginParseSession_e{ "Com_BeginParseSession" };
	// Com_ParseExt(&data, allowLineBreaks) → parseInfo_t*; token is its first field (char[1024]), hence char*.
	symbol<char*(const char**, int)> Com_ParseExt_e{ "Com_ParseExt" };
	symbol<void()>                   Com_EndParseSession_e{ "Com_EndParseSession" };
	symbol<const char*(const char*)> Dvar_GetVariantString_e{ "Dvar_GetVariantString" };

	// R_Cinematic_BinkOpenPath (sub_6EB3B0), vanilla — usercall(filepath@eax, playbackFlags, errText) -> al; caller cleans.
	char Call_R_Cinematic_BinkOpenPath(const char* filepath, unsigned int flags, char* errText)
	{
		static void* fn = reinterpret_cast<void*>(T4M::GetAddress("R_Cinematic_BinkOpenPath"));
		char result;
		__asm
		{
			mov     eax, filepath          // usercall: path in eax
			push    errText                // arg_4 = errText
			push    flags                  // arg_0 = flags (vanilla reads a byte)
			call    fn
			add     esp, 8                 // caller cleans (vanilla retn)
			mov     result, al
		}
		return result;
	}
} // anonymous namespace

// @faithful — sub_6EB5C0, CoD4 R_Cinematic_BinkOpen with WaW's "bik/" subfolder. Returns 1 when opened.
char T4M::R_Cinematic_BinkOpen(const char* filename, char* errText, unsigned int playbackFlags)
{
	char* cwd = Sys_Cwd();
	char  filepath[3][512];

	filepath[1][0] = 0;
	filepath[2][0] = 0;
	if (playbackFlags & CINEMATIC_PLAYBACK_FROM_FASTFILE)
	{
		// vanilla: rawfile in a loaded .ff (requires FROM_MEMORY)
		_snprintf(filepath[0], 0x200u, "bik/%s.%s", filename, "bik");
	}
	else
	{
		// loose files: main\video, then raw\video
		_snprintf(filepath[0], 0x200u, "%s\\main\\video\\%s.%s", cwd, filename, "bik");
		_snprintf(filepath[1], 0x200u, "%s\\raw\\video\\%s.%s", cwd, filename, "bik");
		if ((*T4::engine::fs_game)->current.string[0] != '\0')
		{
			_snprintf(filepath[2], 0x200u, "%s\\video\\%s.%s", va("%s\\%s\\", (*T4::engine::fs_localAppData)->current.string, (*T4::engine::fs_game)->current.string), filename, "bik");
		}
	}

	if ((*T4::engine::fs_game)->current.string[0] != '\0')
	{
		if (Call_R_Cinematic_BinkOpenPath(filepath[2], playbackFlags, errText))
			return 1;
	}
	if (Call_R_Cinematic_BinkOpenPath(filepath[0], playbackFlags, errText))
		return 1;
	return filepath[1][0] && Call_R_Cinematic_BinkOpenPath(filepath[1], playbackFlags, errText);
}

// @wrapper — sub_6EB5C0, usercall(name@esi, errText@edi, playbackFlags@stack); caller cleans 4.
__declspec(naked) void T4M::R_Cinematic_BinkOpen_Wrapper()
{
	__asm
	{
		push    dword ptr [esp+4]    // arg_2 = playbackFlags (arg pile)
		push    edi                  // arg_1 = errText (edi)
		push    esi                  // arg_0 = name (esi)
		call    T4M::R_Cinematic_BinkOpen   // cdecl(name, errText, flags) → al
		add     esp, 0Ch             // our 3 pushes
		ret                          // the caller cleans its flags arg
	}
}

// DISABLED — uncomment this block, the detour below and the two declarations in T4.h to enable.
//static_assert(sizeof(clientUIActive_s) == 0x1C, "clientUIActives stride");
//static_assert(offsetof(clientUIActive_s, connectionState) == 0x10, "connectionState");
//static_assert(offsetof(CinematicGlob, targetCinematicName) == 0x100, "targetCinematicName");
//static_assert(offsetof(snd_local_t, volume) == 0x14, "g_snd.volume");
//
//// @modified — sub_46F170 (CoD4 CIN_PlayCinematic). Vanilla also returns when the name is "Treyarch"
//// and fs_game is set, so mods never get the startup movie once com_introPlayed is 1.
//int T4M::CIN_PlayCinematic(int localClientNum, const char* name, int playbackFlags)
//{
//	if ((*com_introPlayed)->current.enabled && I_strnicmp(name, "Treyarch", 0x7FFFFFFF))
//		return 1;
//
//	if ((playbackFlags & CINEMATIC_PLAYBACK_UI) && !crt_stricmp(cinematicGlob->targetCinematicName, name))
//		return 1;
//
//	const float menuMaster = (*snd_menu_master)->current.value;
//	const float cinematicScale = (*snd_cinematicVolumeScale)->current.value;
//	const float volume = menuMaster * menuMaster * cinematicScale * cinematicScale * 0.75f;
//	EnterCriticalSection(cinematicCritSect);
//	R_Cinematic_StartPlayback_Internal(name, 5, volume);
//	LeaveCriticalSection(cinematicCritSect);
//
//	if (*cls_uiStarted && localClientNum != -1)
//		UI_SetActiveMenu(localClientNum, 0);
//	Con_Close(localClientNum);
//	g_snd->volume.rate = 0.5f;
//	clientUIActives[localClientNum].connectionState[0] = CA_CINEMATIC;
//	g_snd->volume.goal = 0.0f;
//	Voice_StopAllPlayback();
//	return 1;
//}
//
//// @wrapper — usercall(name@eax, localClientNum@ecx, playbackFlags) ; caller cleans 4.
//__declspec(naked) void T4M::CIN_PlayCinematic_Wrapper()
//{
//	__asm
//	{
//		push dword ptr [esp+4]
//		push eax
//		push ecx
//		call T4M::CIN_PlayCinematic
//		add  esp, 0Ch
//		ret
//	}
//}

void PatchT4MAM_Cinematic()
{
	//Detours::X86::DetourFunction(T4M::GetAddress("CIN_PlayCinematic"),
	//	(uintptr_t)&T4M::CIN_PlayCinematic_Wrapper, Detours::X86Option::USE_JUMP);

	// Path builder, through a naked wrapper (usercall esi/edi).
	Detours::X86::DetourFunction((uintptr_t)T4M::GetAddress("R_Cinematic_BinkOpen"),
		(uintptr_t)&T4M::R_Cinematic_BinkOpen_Wrapper, Detours::X86Option::USE_JUMP);
}
