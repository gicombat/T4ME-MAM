// ==========================================================
// T4M project
// 
// Component: clientdll
// Purpose: Changes/functionality related to console.
//
// Initial author: DidUknowiPwn
// Started: 2015-07-12
// ==========================================================
#include "StdInc.h"
#include "t4_headers.h"
#include "T4.h"
#include <string>
#include <safetyhook.hpp>

vec4_t whiteColor = { 8.0f, 8.0f, 8.0f, 1.0f };

using T4::engine::logfile;  // symbol<dvar_t*> (dvars.hpp), vanilla 0x01F552BC — variant-aware

// Force `logfile` dvar to async-write mode. Engine registers it with default 0
// (no archive flag), so console.log is never written unless we flip it. Called
// from Cmd_Init_T4 — runs after Cvar_Init so *logfile is valid.
static void ForceLogfileEnabled()
{
	if (!logfile || !*logfile) 
		return;
	// 0=off, 1=sync, 2=async file write (preferred — flushes more often)
	(*logfile)->current.integer = 2;
	(*logfile)->latched.integer = 2;
	(*logfile)->modified = true;
}

void DrawDvarFlags(dvar_t* dvar)
{
	__int16 flags = dvar->flags;

	const char* flagsString = va("Flags: %s%s%s%s%s%s%s%s%s%s%s%s%s%s",
		(flags & T4::dvar::DVAR_FLAG_ARCHIVE ? "Archive, " : ""),
		(flags & T4::dvar::DVAR_FLAG_USERINFO ? "UserInfo, " : ""),
		(flags & T4::dvar::DVAR_FLAG_SERVERINFO ? "ServerInfo, " : ""),
		(flags & T4::dvar::DVAR_FLAG_SYSTEMINFO ? "SystemInfo, " : ""),
		(flags & T4::dvar::DVAR_FLAG_INIT ? "Init, " : ""),
		(flags & T4::dvar::DVAR_FLAG_LATCH ? "Latch, " : ""),
		(flags & T4::dvar::DVAR_FLAG_ROM ? "Rom, " : ""),
		(flags & T4::dvar::DVAR_FLAG_CHEAT ? "Cheat, " : ""),
		(flags & T4::dvar::DVAR_FLAG_DEVELOPER ? "Developer, " : ""),
		(flags & T4::dvar::DVAR_FLAG_SAVED ? "Saved, " : ""),
		(flags & T4::dvar::DVAR_FLAG_NORESTART ? "NoRestart, " : ""),
		(flags & T4::dvar::DVAR_FLAG_CHANGEABLE_RESET ? "ChangeableReset, " : ""),
		(flags & T4::dvar::DVAR_FLAG_EXTERNAL ? "External, " : ""),
		(flags & T4::dvar::DVAR_FLAG_AUTOEXEC ? "AutoExec" : ""));

	// increase by one line and reset to left side
	T4::engine::conDraw->y += T4::engine::conDraw->fontHeight;
	T4::engine::conDraw->x = T4::engine::conDraw->leftX;

	T4::engine::ConDrawInput_TextLimitChars(flagsString, 40, &whiteColor);
}


void __declspec(naked) drawDetailedDvarMatchStub()
{
	__asm
	{
		push[esp + 12]
		push[esp + 12]
		push[esp + 12]
		call T4::engine::ConDrawInput_TextLimitChars_asm

		push edi
		call DrawDvarFlags
		add esp, 16

		retn
	}
}

void ShowExternalConsole()
{
	DWORD Sys_ShowConsole_f = T4M::GetAddress("Sys_ShowConsole");
	DWORD Sys_AllocHunk = T4M::GetAddress("Sys_AllocHunk");

	__asm call Sys_AllocHunk

	if (enable_scoreboard->current.value)
	{
		nop(T4M::GetAddress("CG_CheckHudObjectiveDisplay"), 5); // disable CG_CheckHudObjectiveDisplay call
		nop(T4M::GetAddress("jmp_onlinegame_dvar_check"), 2); // disable jmp for onlinegame dvar check
	}

	if (disable_intro->current.value)
	{
		nop(T4M::GetAddress("intro_video_call"), 5);	// don't play intro video
	}

	if (con_external->current.value)
		__asm call Sys_ShowConsole_f
}

void FilterConsoleSpam()
{
	nop(T4M::GetAddress("Com_Printf_call_."), 5); // disable Com_Printf call for "."
	nop(T4M::GetAddress("Com_Printf_call_1"), 5); // ^^
	nop(T4M::GetAddress("Com_Printf_call_2"), 5); // ^^
	nop(T4M::GetAddress("Com_Printf_call_3"), 5); // ^^
	// --- had to split this apart since the "." was used for other parts of code, i.e. was causing the "." to show in mods list
	nop(T4M::GetAddress("Com_Printf_call_DebugReportProfileDVars"), 5); // disable DebugReportProfileDVars call
	nop(T4M::GetAddress("Com_Printf_call_4"), 5); // ^^
	nop(T4M::GetAddress("Com_Printf_call_ragdoll"), 5); // disable Com_Printf call for "ragdoll allocation failed"
	nop(T4M::GetAddress("Com_Printf_call_g_numFriends"), 5); // disable Com_Printf call for "g_numFriends is now %i" (internal)
	nop(T4M::GetAddress("Com_Printf_call_nulling_friend"), 5); // disable Com_Printf call for "nulling invite info for friend %s"
	nop(T4M::GetAddress("Com_Printf_call_updating_profile_friend"), 5); // disable Com_Printf call for "updating profile info for friend %s"
	nop(T4M::GetAddress("Com_Printf_call_failed_log"), 5); // disable Com_Printf call for "Failed to log on."
	nop(T4M::GetAddress("Com_Printf_call_5"), 5); // ^^
	nop(T4M::GetAddress("Com_Printf_call_build_version_in_Com_Init_Try_Block_Function"), 5); // disable Com_Printf call for build version in Com_Init_Try_Block_Function
	nop(T4M::GetAddress("Com_Printf_call_upload_bandwidth"), 5); // disable Com_Printf call for "Upload Bandwidth:~"
	nop(T4M::GetAddress("Com_Printf_call_download_bandwidth"), 5); // disable Com_Printf call for "Download Bandwidth:~"
	nop(T4M::GetAddress("Com_sprintf_call_dvar_set"), 5); // disable Com_sprintf call for "dvar set"
	nop(T4M::GetAddress("Com_PrintMessage_call_dvar_set"), 5); // disable Com_PrintMessage call for "dvar set"
}

void PatchT4_ExternalConsole()
{
	Detours::X86::DetourFunction((uintptr_t)T4M::GetAddress("ShowExternalConsole_callsite"), (uintptr_t)&ShowExternalConsole, Detours::X86Option::USE_CALL);
}

void PatchT4_ConsoleBox()
{	
	// call our functionality to draw another line
	callp(T4M::GetAddress("drawDetailedDvarMatch_callsite"), drawDetailedDvarMatchStub, PATCH_CALL);
	*(BYTE*)T4M::GetAddress("con_box_lineCount") = 3; // increase line number for box
}

void testCmd_f()
{
	T4::engine::Com_Printf(0, "Surprise motherfucker. You have: ^3%i ^7args passed\n", T4::engine::Cmd_Argc() - 1);
}

void __cdecl DB_ListAssetPool_f()
{
	char* v0; // eax@4
	char* v1; // eax@6
	XAssetType type; // ST24_4@6
	signed int i; // [sp+10h] [bp-Ch]@2

	unsigned int* g_poolSize = (unsigned int*)T4M::GetAddress("g_poolSize");

	if (T4::engine::Cmd_Argc() >= 2)
	{
		v1 = T4::engine::Cmd_Argv(1);
		type = (XAssetType)atoi(v1);
		T4M::DB_ListAssetPool(type, false);
	}
	else
	{
		T4::engine::Com_Printf(0, "listassetpool <poolnumber>: lists all the assets in the specified pool\n");
		for (i = 0; i < ASSET_TYPE_MAX; ++i)
		{
			v0 = T4M::DB_GetXAssetTypeName(i);
			T4::engine::Com_Printf(0, "%d %s %i\n", i, v0, g_poolSize[i]);
		}
	}
}

void DB_ListAssetCounts_f()
{
	T4::engine::Com_Printf(0, "Listing assets in all pools.\n");

	for (int i = 0; i < ASSET_TYPE_MAX; ++i)
	{
		T4M::DB_ListAssetPool((XAssetType)i, true);
	}
}

extern "C" void __cdecl T4M_DumpConfigStrings(int start, int end); // PatchT4MAM_ConfigStrings.cpp

// listconfigstrings [start] [end] — dump the live config-string table (hex args ok, e.g. 0xBF0 0xFF0).
void ListConfigStrings_f()
{
	int start = -1, end = -1;
	if (T4::engine::Cmd_Argc() >= 2) start = (int)strtol(T4::engine::Cmd_Argv(1), 0, 0);
	if (T4::engine::Cmd_Argc() >= 3) end   = (int)strtol(T4::engine::Cmd_Argv(2), 0, 0);
	T4M_DumpConfigStrings(start, end);
}

void NullFunction()
{
}

void EnableVulkan()
{	
	LPCSTR Str1;
	CHAR buf[255];
	wsprintf(buf, "%u", (int)vulkan->current.boolean);
	Str1 = buf;

	WritePrivateProfileString("Options", "EnableVulkan", Str1, CONFIG_FILE_LOCATION);
}

void DisableVulkan()
{
	LPCSTR Str1;
	CHAR buf[255];
	wsprintf(buf, "%u", 0);
	Str1 = buf;

	WritePrivateProfileString("Options", "EnableVulkan", Str1, CONFIG_FILE_LOCATION);
}

void SwitchModes()
{
	if (is_watching_for_switch_mode_input->current.boolean == true)
	{
		switch_mode_input_pressed->current.boolean = true;
	}
}

void CL_ResetViewport();

// P3 — `addrmapcheck`: dead CSV keys, and live keys missing a variant column.
namespace
{
	struct AddrMapAudit
	{
		int rows, unused, usedNoGer, usedNoDef;
		bool listNames;
	};

	void AddrMapAudit_Row(const T4M::AddrMapRow& row, void* ctx)
	{
		AddrMapAudit* a = (AddrMapAudit*)ctx;
		++a->rows;

		if (!row.used) {
			++a->unused;
			if (a->listNames)
				T4::engine::Com_Printf(0, "  ^3unused^7   %s\n", row.name);
			return;
		}
		if (!row.hasDef) {
			++a->usedNoDef;
			T4::engine::Com_Printf(0, "  ^1no default^7 %s\n", row.name);
		}
		if (!row.hasGer) {
			++a->usedNoGer;
			T4::engine::Com_Printf(0, "  ^1no ger^7     %s\n", row.name);
		}
	}
}

void AddrMapCheck_f()
{
	AddrMapAudit audit = { 0, 0, 0, 0, false };
	// "addrmapcheck all" also lists the dead keys by name; they are noisy.
	if (T4::engine::Cmd_Argc() >= 2)
		audit.listNames = true;

	T4::engine::Com_Printf(0, "[T4M] addr_mapping audit (variant=%s)\n",
		T4M::ExeVariantName(T4M::CurrentExeVariant()));
	T4M::AddrMap_ForEach(AddrMapAudit_Row, &audit);
	T4::engine::Com_Printf(0,
		"  %d rows, %d never resolved, %d resolved without a 'ger' value, %d without a 'default'\n",
		audit.rows, audit.unused, audit.usedNoGer, audit.usedNoDef);
}

void Cmd_Init_T4()
{
	DWORD Cmd_Init_T4 = T4M::GetAddress("Com_StartupVariables");

	__asm call Cmd_Init_T4

	ForceLogfileEnabled();

	//Cmd_AddCommand("testcmd", testCmd_f);
	T4M::Cmd_AddCommand("listassetpool", DB_ListAssetPool_f);
	T4M::Cmd_AddCommand("listassetcounts", DB_ListAssetCounts_f);
	T4M::Cmd_AddCommand("listconfigstrings", ListConfigStrings_f);
	// UINT disableIntro = GetPrivateProfileInt("Options", "DisableIntro", 0, CONFIG_FILE_LOCATION);
	// if (disableIntro == 1)
	// {
	// 	nop(0x59D68B, 5);	// don't play intro video
	// }

	T4M::Cmd_AddCommand("enable_vulkan", EnableVulkan);
	T4M::Cmd_AddCommand("disable_vulkan", DisableVulkan);
	T4M::Cmd_AddCommand("switch_modes", SwitchModes);
	//Cmd_AddCommand("load_t4m", LoadConfig);
	T4M::Cmd_AddCommand("resetviewport", CL_ResetViewport);
	// Memory / relocation diagnostics — see PatchT4MemoryLimits.cpp
	// TODO: gate these three behind a debug mode (form still to be decided:
	// vanilla `developer` dvar, a dedicated t4m_debug dvar, or #ifdef _DEBUG).
	// Left ungated for now so they can be run against a Release build.
	T4M::Cmd_AddCommand("verifyrelocs", T4M::VerifyRelocations);
	T4M::Cmd_AddCommand("validateassetpool", T4M::ValidateAssetEntryPool);
	T4M::Cmd_AddCommand("listassetcaps", T4M::ListAssetCaps);
	T4M::Cmd_AddCommand("addrmapcheck", AddrMapCheck_f);
	T4M::Cmd_AddCommand("sl_dump", T4M::SL_DumpStrings_f);
	T4M::Cmd_AddCommand("bonelimit_ab", T4M::BoneLimit_PoseAB_f);
	T4M::Cmd_AddCommand("sling_info", T4M::Sling_Info_f);
	T4M::Cmd_AddCommand("ik_hand_info", T4M::HandIK_Info_f);
	T4M::Cmd_AddCommand("watch_info", T4M::Watch_Info_f);
	T4M::Cmd_AddCommand("smodel_info", T4M::StaticModelLimit_Info_f);
}

void ShitTest()
{
	for (int i = 0; i < ASSET_TYPE_MAX; ++i)
	{
		T4M::DB_ListAssetPool((XAssetType)i, true);
	}
}


void PatchT4_ConsoleCommands()
{
	Detours::X86::DetourFunction((uintptr_t)T4M::GetAddress("Cmd_Init_callsite"), (uintptr_t)&Cmd_Init_T4, Detours::X86Option::USE_CALL);
	//Detours::X86::DetourFunction((PBYTE)0x00608D16, (PBYTE)&ShitTest, Detours::X86Option::USE_CALL);
}

const char* Draw_G_Ents()
{
	int entityCount = *(WORD*)T4M::GetAddress("numGEntities"); // or known as numGEntities or max_ents, it's the highest amount of entities loaded
	gentity_s* freeEntity = *(gentity_s**)T4M::GetAddress("e"); // or known as the 'e' from t6r
	const char* s;

	while (freeEntity)
	{
		entityCount--;
		freeEntity = (gentity_s*)freeEntity->nextFree;
	}

	s = va("%i/2047", entityCount + 1); // current / max (expanded from 1023 to 2047 by T4M entity pool patch)

	return s;
}

void PatchT4_GetGEnts()
{
	// override the lvl free msg
	PatchMemory(T4M::GetAddress("lvl_free_msg"), (PBYTE)" total ents", 11);
	// detour the va call
	Detours::X86::DetourFunction((uintptr_t)T4M::GetAddress("Draw_G_Ents_callsite"), (uintptr_t)&Draw_G_Ents, Detours::X86Option::USE_CALL);
	// remove verbose from cg_drawfps array, ends due to null terminator
	*(DWORD*)T4M::GetAddress("cg_drawfps_array_verbose") = 0;
	// change jl to jmp, never executes cg_drawfps 3
	PatchMemory(T4M::GetAddress("stop_cg_drawfps_3"), (PBYTE)"\xE9\x12\x03\x00\x00", 5);
}

void PatchT4_Console()
{
	// observation only: who overran the engine's va() (sub_5F6D80, 16 x 1024 bytes); its Com_Error follows unchanged.
	// At the error site: [esp] saved esi, [esp+4] return address, [esp+8] format; esi = the truncated text
	static auto va_overrun_hook = safetyhook::create_mid(T4M::GetAddress("Com_FormatMsg_overrun"), [](SafetyHookContext& ctx)
	{
		const uintptr_t ret = *reinterpret_cast<uintptr_t*>(ctx.esp + 4);
		const char* fmt = *reinterpret_cast<const char**>(ctx.esp + 8);
		const char* text = reinterpret_cast<const char*>(ctx.esi);
		T4::engine::Com_Printf(0, "^1va() overrun: call at 0x%08X, format \"%.160s\", text \"%.160s\"\n",
			static_cast<unsigned>(ret - 5), fmt ? fmt : "(null)", text ? text : "(null)");
		// a script error message (cannot concat...): the server script stack, as the runtime error print does
		T4::engine::scrVmPub_t* vm = T4::engine::gScrVmPub;
		if (vm && vm->function_count > 0 && vm->function_count <= 32)
		{
			for (int i = vm->function_count - 1; i >= 0; --i)
			{
				T4::engine::Com_Printf(0, "^1  script frame %i:\n", i);
				T4::engine::Scr_PrintPrevCodePos(vm->function_frame_start[i].fs.pos, T4::engine::SCRIPTINSTANCE_SERVER,
					T4::engine::CON_CHANNEL_DONT_FILTER, 0);
			}
		}
	});

	con_external = T4::dvar::Dvar_RegisterBool(0, "con_external", T4::dvar::DVAR_FLAG_ARCHIVE, "Enable the external console (requires restart).");
	enable_scoreboard = T4::dvar::Dvar_RegisterBool(0, "enable_scoreboard", T4::dvar::DVAR_FLAG_ARCHIVE, "Enable the scoreboard in solo play (requires restart).");
	disable_intro = T4::dvar::Dvar_RegisterBool(0, "disable_intro", T4::dvar::DVAR_FLAG_ARCHIVE, "Show the intro video.");
	is_watching_for_switch_mode_input = T4::dvar::Dvar_RegisterBool(0, "i_watching_sm_input", T4::dvar::DVAR_FLAG_CHANGEABLE_RESET, "Hackou boolean to help register a new input.");
	switch_mode_input_pressed = T4::dvar::Dvar_RegisterBool(0, "i_sm_pressed", T4::dvar::DVAR_FLAG_CHANGEABLE_RESET, "Hackou boolean to help register a new input.");
	loadout_preset_usa = T4::dvar::Dvar_RegisterInt(0, "loadout_preset_usa", 0, 25, T4::dvar::DVAR_FLAG_ARCHIVE, "Parameter for loadoutsetup");
	loadout_preset_rus = T4::dvar::Dvar_RegisterInt(0, "loadout_preset_rus", 0, 25, T4::dvar::DVAR_FLAG_ARCHIVE, "Parameter for loadoutsetup");
	censored_ver = T4::dvar::Dvar_RegisterBool(0, "censored_ver", T4::dvar::DVAR_FLAG_ARCHIVE, "Indicate if we want to play as a censored version (aka german) or uncensored version");
	// Read-only mirror of the cap actually in force, for GSC (getdvarint). Left at
	// the vanilla value until PatchT4MAM_ActorLimit reports a successful patch.
	ai_max_actors = T4::dvar::Dvar_RegisterInt(32, "t4m_aiMaxActors", 32, 127, T4::dvar::DVAR_FLAG_ROM, "Simultaneous AI cap actually in force.");
	ai_ring_watch = T4::dvar::Dvar_RegisterBool(0, "t4m_aiRingWatch", T4::dvar::DVAR_FLAG_ARCHIVE, "Log when the client actor ring runs out of history and a snapshot is dropped (requires restart).");
	ai_sentinel_check = T4::dvar::Dvar_RegisterBool(0, "t4m_aiSentinelCheck", T4::dvar::DVAR_FLAG_NONE, "Each server frame, verify no vanilla code still writes actor_s::sentientInfo / vis_blockers (moved to a side table). Logs the first hit per actor.");
	friendlyNameHealthColorAll = T4::dvar::Dvar_RegisterBool(0, "friendlyNameHealthColorAll", T4::dvar::DVAR_FLAG_ARCHIVE, "Color every displayed friendly name by the target's health.");
	friendlyNameHealthColorPow = T4::dvar::Dvar_RegisterFloat("friendlyNameHealthColorPow", 1.0f, 0.1f, 8.0f, T4::dvar::DVAR_FLAG_ARCHIVE, "Curve applied to the health->color ramp (>1 keeps the healthy color longer).");
	friendlyNameHealthColorRedAt = T4::dvar::Dvar_RegisterFloat("friendlyNameHealthColorRedAt", 0.20f, 0.0f, 0.9f, T4::dvar::DVAR_FLAG_ARCHIVE, "Health fraction at which the last ramp stop is fully reached; below it the color stays pinned there.");
	// Ramp stops below the 100% one, which is friendlyNameFontColor itself. The
	// 75/50/25/0 names are ramp quarters, not health percentages: they land at
	// 80/60/40/20% health with the default friendlyNameHealthColorRedAt of 0.20.
	friendlyNameHealthColor75 = T4::dvar::Dvar_RegisterVec4("friendlyNameHealthColor75", 0.95f, 1.00f, 0.78f, 0.70f, T4::dvar::DVAR_FLAG_ARCHIVE, "Friendly name color at the first ramp quarter.");
	friendlyNameHealthColor50 = T4::dvar::Dvar_RegisterVec4("friendlyNameHealthColor50", 1.00f, 1.00f, 0.55f, 0.70f, T4::dvar::DVAR_FLAG_ARCHIVE, "Friendly name color at the ramp midpoint.");
	friendlyNameHealthColor25 = T4::dvar::Dvar_RegisterVec4("friendlyNameHealthColor25", 1.00f, 0.80f, 0.45f, 0.70f, T4::dvar::DVAR_FLAG_ARCHIVE, "Friendly name color at the third ramp quarter.");
	friendlyNameHealthColor0  = T4::dvar::Dvar_RegisterVec4("friendlyNameHealthColor0",  1.00f, 0.45f, 0.45f, 0.70f, T4::dvar::DVAR_FLAG_ARCHIVE, "Friendly name color at the ramp end (friendlyNameHealthColorRedAt health and below).");
	sling_enable = T4::dvar::Dvar_RegisterBool(1, "sling_enable", T4::dvar::DVAR_FLAG_ARCHIVE, "Simulate the j_sling_ bones of models (weapon slings). 0 = vanilla pose.");
	sling_gravity = T4::dvar::Dvar_RegisterFloat("sling_gravity", 800.0f, 0.0f, 4000.0f, T4::dvar::DVAR_FLAG_NONE, "Sling gravity, units/s^2.");
	sling_damping = T4::dvar::Dvar_RegisterFloat("sling_damping", 0.04f, 0.0f, 1.0f, T4::dvar::DVAR_FLAG_NONE, "Sling velocity loss per 1/60 s (frame-rate independent).");
	sling_stiffness = T4::dvar::Dvar_RegisterFloat("sling_stiffness", 0.025f, 0.0f, 1.0f, T4::dvar::DVAR_FLAG_NONE, "Pull of the sling back to its modeled shape per 1/60 s (frame-rate independent).");
	sling_iterations = T4::dvar::Dvar_RegisterInt(4, "sling_iterations", 1, 16, T4::dvar::DVAR_FLAG_NONE, "Sling length-constraint iterations per step.");
	sling_resetDist = T4::dvar::Dvar_RegisterFloat("sling_resetDist", 48.0f, 1.0f, 1024.0f, T4::dvar::DVAR_FLAG_NONE, "Anchor jump in one frame that snaps the sling back to its modeled shape.");
	sling_collide = T4::dvar::Dvar_RegisterBool(1, "sling_collide", T4::dvar::DVAR_FLAG_NONE, "Keep the sling out of the carrier's torso, arms and thighs, and out of the weapon (LOD0 geometry).");
	sling_vmInertia = T4::dvar::Dvar_RegisterFloat("sling_vmInertia", 0.2f, 0.0f, 1.0f, T4::dvar::DVAR_FLAG_NONE, "Viewmodel sling: share of the view motion it lags behind. 1 = world physics, 0 = only gravity and animations move it.");
	sling_vmStiffness = T4::dvar::Dvar_RegisterFloat("sling_vmStiffness", 0.005f, 0.0f, 1.0f, T4::dvar::DVAR_FLAG_NONE, "Viewmodel sling: sling_stiffness for the viewmodel (lower = hangs more with the view pitch).");
	cg_thirdPersonShoulderRange = T4::dvar::Dvar_RegisterFloat("cg_thirdPersonShoulderRange", 60.0f, 0.0f, 512.0f, T4::dvar::DVAR_FLAG_ARCHIVE, "cg_thirdPerson 3: camera distance behind the eye.");
	cg_thirdPersonShoulderSide = T4::dvar::Dvar_RegisterFloat("cg_thirdPersonShoulderSide", 18.0f, 0.0f, 128.0f, T4::dvar::DVAR_FLAG_ARCHIVE, "cg_thirdPerson 3: camera offset to the shoulder (sprint while aiming and standing still swaps it).");
	cg_thirdPersonShoulderUp = T4::dvar::Dvar_RegisterFloat("cg_thirdPersonShoulderUp", 6.0f, -64.0f, 64.0f, T4::dvar::DVAR_FLAG_ARCHIVE, "cg_thirdPerson 3: camera height above the eye.");
	// 0x1000: setsaveddvar only (0x516B15), saved in savegames (sub_5EFD10), reset at map start (sub_501810)
	watch_clock = T4::dvar::Dvar_RegisterFloat("watch_clock", -1.0f, -1.0f, 1440.0f, T4::dvar::DVAR_FLAG_CHANGEABLE_RESET, "Player's wristwatch: minutes since midnight when gettime() is 0 (setsaveddvar at level start). -1 = PC clock.");
	watch_beat = T4::dvar::Dvar_RegisterInt(5, "watch_beat", 0, 10, T4::dvar::DVAR_FLAG_ARCHIVE, "Player's wristwatch: steps of the hands per second (5 = 18,000 beats/h movement). 0 = continuous.");
	// 0x1000: the only flag setsaveddvar accepts (0x516B15); setdvar refuses any engine dvar
	trigger_useRadius = T4::dvar::Dvar_RegisterFloat("trigger_useRadius", 72.0f, 0.0f, 512.0f, T4::dvar::DVAR_FLAG_CHANGEABLE_RESET,"Eye to centre distance under which a trigger_use, a weapon or a usable entity is offered (vanilla 72; CoD3 100).");
	ik_hand_enable = T4::dvar::Dvar_RegisterBool(1, "ik_hand_enable", T4::dvar::DVAR_FLAG_ARCHIVE, "Move the left hand of actors onto tag_ik_hand_left of their weapon. 0 = vanilla pose.");
	ik_hand_rFull = T4::dvar::Dvar_RegisterFloat("ik_hand_rFull", 5.0f, 0.0f, 50.0f, T4::dvar::DVAR_FLAG_NONE, "Left-hand IK at full weight while the animated wrist is within this distance of the weapon axis.");
	ik_hand_rZero = T4::dvar::Dvar_RegisterFloat("ik_hand_rZero", 6.5f, 0.0f, 50.0f, T4::dvar::DVAR_FLAG_NONE, "Left-hand IK off beyond this distance of the animated wrist to the weapon axis.");
	ik_hand_xZero = T4::dvar::Dvar_RegisterFloat("ik_hand_xZero", -10.0f, -50.0f, 50.0f, T4::dvar::DVAR_FLAG_NONE, "Left-hand IK off with the animated wrist behind this point of the weapon axis (rear grips).");
	ik_hand_xFull = T4::dvar::Dvar_RegisterFloat("ik_hand_xFull", -8.5f, -50.0f, 50.0f, T4::dvar::DVAR_FLAG_NONE, "Left-hand IK at full weight with the animated wrist ahead of this point of the weapon axis.");
	ik_hand_slide = T4::dvar::Dvar_RegisterFloat("ik_hand_slide", 1.5f, 0.0f, 50.0f, T4::dvar::DVAR_FLAG_NONE, "How far the left hand may stay from tag_ik_hand_left when the anim holds the gun elsewhere (0 = on the tag).");
	ik_hand_tagRotX = T4::dvar::Dvar_RegisterFloat("ik_hand_tagRotX", 0.0f, -180.0f, 180.0f, T4::dvar::DVAR_FLAG_NONE, "Tuning: turn tag_ik_hand_left about its own X (degrees, on top of the -90 tag convention), before Y and Z.");
	ik_hand_tagRotY = T4::dvar::Dvar_RegisterFloat("ik_hand_tagRotY", 0.0f, -180.0f, 180.0f, T4::dvar::DVAR_FLAG_NONE, "Tuning: turn tag_ik_hand_left about its own Y (degrees), after X.");
	ik_hand_tagRotZ = T4::dvar::Dvar_RegisterFloat("ik_hand_tagRotZ", 0.0f, -180.0f, 180.0f, T4::dvar::DVAR_FLAG_NONE, "Tuning: turn tag_ik_hand_left about its own Z (degrees), after X and Y.");
	turret_debug = T4::dvar::Dvar_RegisterBool(0, "turret_debug", T4::dvar::DVAR_FLAG_NONE, "Print, once per second per AI turret: aim point, target eye, pitch row and pitch cap (observation only).");
	clipHide_debug = T4::dvar::Dvar_RegisterBool(0, "clipHide_debug", T4::dvar::DVAR_FLAG_NONE, "Print each change of the view weapon's clip with its clipHideEffect / clipHideSound and what is played (observation only).");
	clipHide_debugTest = T4::dvar::Dvar_RegisterBool(0, "clipHide_debugTest", T4::dvar::DVAR_FLAG_NONE, "With clipHide_debug: play the weapon's viewFlashEffect and pickupSoundPlayer in place of clipHideEffect / clipHideSound.");
	fx_drawModelsWithViewModel = T4::dvar::Dvar_RegisterBool(1, "fx_drawModelsWithViewModel", T4::dvar::DVAR_FLAG_NONE, "Draw FX model elements flagged drawWithViewModel in the view model depth range, like the gun and hands. 0 = vanilla: drawn as world models, hidden behind the view model.");

	*(BYTE*)T4M::GetAddress("ingame_console_enable") = 0xEB; // force enable ingame console
	FilterConsoleSpam();

	PatchT4_GetGEnts();
	PatchT4_ConsoleCommands();
	PatchT4_ConsoleBox();
	PatchT4_ExternalConsole();
}