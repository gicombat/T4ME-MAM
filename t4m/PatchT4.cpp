// ==========================================================
// T4M project
// 
// Component: clientdll
// Purpose: World at War patches
//
// Initial author: UNKNOWN
// Started: 2015-07-08
// ==========================================================

#include "StdInc.h"
#include "MemoryMgr.h"
#include "IniReader.h"
#include <safetyhook.hpp>

void loadGameOverlay();
void LAACheck();
void PatchT4();
void PatchT4_MemoryLimits();
void PatchT4_Branding();
void PatchT4_Console();
void PatchT4_Dvars();
void PatchT4_Menus();
void PatchT4_NoBorder();
void PatchT4_PreLoad();
void PatchT4MAM_WeaponDef();
void PatchT4MAM_LowReady();
void PatchT4MAM_Reload();
void PatchT4MAM_AnimVariants();
void PatchT4MAM_ClipHideTags();
void PatchT4MAM_FxViewModel();
void PatchT4MAM_WeaponAltMode();
void PatchT4_Script();
void PatchT4_SteamDRM();
void PatchT4_FileDebug();
void PatchT4_Load();
void PatchT4MAM_Override();
void PatchT4MAM_SysError();
void PatchT4MAM_WeaponState();
void PatchT4MAM_ModelIndex();
void PatchT4MAM_ConfigStrings();
void PatchT4MAM_Loopback();
void PatchT4MAM_Cinematic();
void PatchT4MAM_FriendOverlay();
void PatchT4MAM_FsPakOpen();
void PatchT4_Mem();
void PatchT4_AssetPool();
void PatchT4MAM_ActorLimit();
void PatchT4MAM_ActorModelDiag();
void PatchT4MAM_ScriptMemory();
void PatchT4MAM_ScriptStrings();
void PatchT4MAM_ScriptPrecache();
void PatchT4MAM_AnimCmdNet();
void PatchT4MAM_DObjPose();
void PatchT4MAM_BoneLimit();
void PatchT4MAM_RigidWetness();
void PatchT4MAM_ModArena();
void PatchT4MAM_UseRadius();
void PatchT4MAM_ThirdPerson();
void PatchT4MAM_StaticModelLimit();
void PatchT4MP();
void PatchT4E_Window();
void PatchT4E_Shaders();
void PatchT4E_Render();

void PatchT4E_Weapons();
void PatchT4E_Pathing();

void PatchT4E_Input();

void PatchT4E_UI();

void Sys_RunInit()
{
	if (T4M::IsMpVersion())
	{
		PatchT4MP();
	}
	else
	{
		LAACheck();
		PatchT4();
	}
}

void PatchT4()
{
	//*(const char**)0x00840FF0 = "raw";
	PatchT4_SteamDRM();
	PatchT4MAM_ScriptMemory(); // script string table 25 000 -> 65 536, memory-tree nodes 12 -> 24 bytes (before any hook copies a site)
	PatchT4_PreLoad();
	// SetLowReady — WeaponDef extension (size + parser) must run before MemoryLimits.
	PatchT4MAM_WeaponDef();
	PatchT4_MemoryLimits();
	PatchT4_Branding();
	PatchT4_Console();

	PatchT4_Dvars();
	PatchT4_Menus();
	PatchT4_NoBorder();
	PatchT4_Script();
	PatchT4_Load();
	PatchT4MAM_Override();
	PatchT4MAM_SysError(); // Sys_Error off the main thread: message box instead of console deadlock
	PatchT4MAM_WeaponState();
	PatchT4MAM_LowReady();
	PatchT4MAM_Reload(); // closedBolt / reloadAmmoAddEmpty / reloadStartEmpty reconstructions (plan_weapon_reload_ext.md)
	PatchT4MAM_AnimVariants(); // weapon anim variants (plan_weapon_anim_variants.md)
	PatchT4MAM_ClipHideTags(); // clipHideEffect / clipHideSound on the shot (plan_weapon_clip_hide_tags.md)
	PatchT4MAM_FxViewModel(); // FX model elements flagged drawWithViewModel drawn in the view model depth range
	PatchT4MAM_WeaponAltMode(); // shared-ammo alt chains + altModeInHandOnly (analysis/weapon_altmode_RE.md)
	PatchT4MAM_ModelIndex(); // faithful G_ModelIndex recon + detour (instrumented)
	PatchT4MAM_ConfigStrings(); // CS subsystem reconstruction (detours gated OFF until flip)
	PatchT4MAM_Loopback(); // enlarge SP loopback packet queue (16 -> 128 slots) for >520-model gamestates
	PatchT4MAM_Cinematic();
	PatchT4MAM_FriendOverlay(); // faithful G_UpdateFriendlyOverlay recon + health-based name color
	PatchT4MAM_FsPakOpen(); // fixes the shared-master race in the .iwd open path
	PatchT4_Mem(); // full memory-subsystem detour — Phase 1: flat-hunk temp-high (faithful)
	PatchT4_AssetPool(); // C++ migration of all 13 g_assetEntryPool DB functions (MemoryLimits byte-patches retired)
	PatchT4MAM_ActorLimit(); // AI cap 32 -> 64, all phases (always on, no gate)
	PatchT4MAM_ActorModelDiag(); // "Deleting AI without a model": prints the model the aitype scripts expect (observation)
	PatchT4MAM_ScriptStrings(); // sl_dump + dumps on the two script-memory errors (observation)
	PatchT4MAM_ScriptPrecache(); // MAX_PRECACHE_ENTRIES 1024 -> 4096 (coop client recompiles the server GSC)
	PatchT4MAM_AnimCmdNet(); // coop: XAnim command animIndex / rootAnimIndex 11 -> 13 bits
	PatchT4MAM_DObjPose(); // pose reconstructions: actor left-hand IK + simulated j_sling_ bones (plan_ai_left_hand_ik.md, plan_weapon_sling_physics.md)
	PatchT4MAM_BoneLimit(); // bones per DObj 128 -> 200, 256-bit masks (plan_bone_limit_assembly_increase.md)
	PatchT4MAM_RigidWetness(); // RB_TessXModelRigid: wetness on rigid DObj surfaces (helmets), analysis/wetness_pipeline_RE.md
	PatchT4MAM_ModArena(); // mod.arena: no 1 KB cap, NUL-terminated buffer
	PatchT4MAM_UseRadius(); // use radius 72 -> dvar trigger_useRadius (CoD3 ports: 100)
	PatchT4MAM_ThirdPerson(); // cg_thirdPerson 3: shoulder camera, shots towards the crosshair (plan_thirdperson_mode3.md)
	PatchT4MAM_StaticModelLimit(); // static models lit per frame 3072 -> 7168 (analysis/static_model_lighting_limit_RE.md)
	PatchT4E_Window();
	PatchT4E_Shaders();
	PatchT4E_Render();

	PatchT4E_UI();

	//	PatchT4E_Weapons(); No need for MAM
	PatchT4E_Pathing();

	PatchT4E_Input();

	// check if game got started using steam
	if (!GetModuleHandle("gameoverlayrenderer.dll"))
		loadGameOverlay();
}

void* T4M::Sys_MemCpyFix(void* a1, void** a2, int len)
{
	return memcpy(a1, a2, len);
}

void PatchT4_PreLoad()
{
	Detours::X86::DetourFunction(T4M::GetAddress("Sys_MemCpy"), (uintptr_t)&T4M::Sys_MemCpyFix);
	nop(T4M::GetAddress("Com_DvarDump_callsite_ComInit"), 5); // disable Com_DvarDump from Com_Init_Try_Block_Function 
	nop(T4M::GetAddress("Sys_CreateSplash"), 5); // disable Sys_CreateSplash
	//nop(0x005FF698, 5); // disable Sys_CheckCrashOrRerun
	//nop(0x005FE685, 5); // disable Sys_HasConfigureChecksumChanged

	// as done in Juiced Patch https://github.com/kobraworksmodding/Saints-Row-2-Juiced-Patch/blob/main/Monkey%20Patch/Audio/XACT.cpp , although SR2 uses XACT and XACT's version is supposed to be inline with XAudio,
	// in SR2 this might cause a rare crash to occur that I've fixed there, hopefully this doesn't raise much issues - Clippy95
	UINT useFixedXAudio = GetPrivateProfileInt("Fixes", "UseFixedXAudio", 0, CONFIG_FILE_LOCATION);
	if (useFixedXAudio != 0)
	{
		GUID xaudio = { 0x4c5e637a, 0x16c7, 0x4de3, 0x9c, 0x46, 0x5e, 0xd2, 0x21, 0x81, 0x96, 0x2d }; // XAudio 2.3
		Memory::VP::Patch(T4M::GetAddress("xaudio"), xaudio); //xaudio
	}

	// Increase hunk total
	Memory::VP::Patch<uint32_t>(T4M::GetAddress("hunk_total"), 15728640); //hunk total

	// Don't know why but break loading save for now, so let's keep it commented ...
	// Remove duplicate calls in serverthread
	// Memory::VP::Nop(T4M::GetAddress("duplicate_call_serverthread"), 0x2D);

}

void PatchT4_SteamDRM()
{
	// check if steam exe before continuing, fixes LAN issues, code from ineedbots.
	if (!T4M::IsSteamVersion())
		return;

	// Per-variant decrypted .text resource (OEP 0x3AF316 measured identical for ENG & GER).
	int t4m_resId = T4M::IsGermanVersion() ? IDB_TEXT_GER : IDB_TEXT;

	// Replace encrypted .text segment
	DWORD size = 0x3EA000;
	std::string data = GetBinaryResource(t4m_resId);
	uncompress((unsigned char*)0x401000, &size, (unsigned char*)data.data(), data.size());

	// Apply new entry point
	HMODULE hModule = GetModuleHandle(NULL);
	PIMAGE_DOS_HEADER header = (PIMAGE_DOS_HEADER)hModule;
	PIMAGE_NT_HEADERS ntHeader = (PIMAGE_NT_HEADERS)((DWORD)hModule + header->e_lfanew);
	ntHeader->OptionalHeader.AddressOfEntryPoint = 0x3AF316;
}

void PatchT4_Menus()
{
	dvar_t* enable_scoreboard = T4::dvar::Dvar_RegisterBool(0, "enable_scoreboard", DVAR_FLAG_ARCHIVE, "Enable the scoreboard in solo play (requires restart).");

	if (enable_scoreboard->current.value)
	{
		nop(T4M::GetAddress("CG_CheckHudObjectiveDisplay"), 5); // disable CG_CheckHudObjectiveDisplay call
		nop(T4M::GetAddress("jmp_onlinegame_dvar_check"), 2); // disable jmp for onlinegame dvar check (jmp_onlinegame_dvar_check)
	}

	static auto CG_CheckHudObjectiveDisplay_hook = safetyhook::create_mid(T4M::GetAddress("CG_CheckHudObjectiveDisplay_ZombieCheck"), [](SafetyHookContext& ctx)
	{
		if (T4M::isZombieMode())
			ctx.eip = retptr;
	});

	//nop(0x437ACC, 5); // disable CG_CheckHudObjectiveDisplay call
	//nop(0x6680D2, 2); // disable jmp for onlinegame dvar check
	static auto onlinegame_dvar_check = safetyhook::create_mid(T4M::GetAddress("onlinegame_dvar_check_hook"), [](SafetyHookContext& ctx)
	{
		if (T4M::isZombieMode())
			ctx.eip = T4M::GetAddress("draw_scoreboard_new1_hook");
	});

	Memory::VP::Nop(T4M::GetAddress("set_352B4D8_flag"), 10);

	static auto draw_scoreboard_new1 = safetyhook::create_mid(T4M::GetAddress("draw_scoreboard_new1_hook"), [](SafetyHookContext& ctx)
	{
		T4::engine::cg_s* cgArray = (T4::engine::cg_s*)T4M::GetAddress("cgArray");

		if (cgArray->nextSnap && cgArray->nextSnap->ps.pm_type == T4::engine::pmtype_t::PM_INTERMISSION)
		{
			ctx.eip = T4M::GetAddress("scoreboard_intermission_resume");
			return;
		}

	});

}

// code from https://github.com/momo5502/cod-mod/
void loadGameOverlay()
{
	try
	{
		std::string m_steamDir;
		HKEY hRegKey;

		if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software\\Valve\\Steam", 0, KEY_QUERY_VALUE, &hRegKey) == ERROR_SUCCESS)
		{
			char pchSteamDir[MAX_PATH];
			DWORD dwLength = sizeof(pchSteamDir);
			RegQueryValueExA(hRegKey, "InstallPath", NULL, NULL, (BYTE*)pchSteamDir, &dwLength);
			RegCloseKey(hRegKey);

			m_steamDir = pchSteamDir;
		}
		// causes a stack overflow if left in
		//Com_Printf(0, "Loading %s\\gameoverlayrenderer.dll...\n", m_steamDir.c_str());
		HMODULE overlay = LoadLibrary(va("%s\\gameoverlayrenderer.dll", m_steamDir.c_str()));

		if (overlay)
		{
			FARPROC _SetNotificationPosition = GetProcAddress(overlay, "SetNotificationPosition");

			if (_SetNotificationPosition)
			{
				((void(*)(uint32_t))_SetNotificationPosition)(1);
			}
		}
	}
	catch (int e)
	{
		//Com_Printf(0, "Failed to inject Steam's gameoverlay: %d", e);
	}
}