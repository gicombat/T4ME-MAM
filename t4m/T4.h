#pragma once

typedef void(__cdecl * xcommand_t)(void);

enum bitsShit
{
	MEMORY_NODE_BITS = 0x10,
	MEMORY_NODE_COUNT = 0x10000,
	MT_SIZE = 0x100000,
	REFSTRING_STRING_OFFSET = 0x4,
};

struct __declspec(align(4)) RefString
{
	union bitsShit;
	char str[1];
};

#include "include/hexrays_defs.h"
// game.hpp defines symbol<>/WEAK then pulls in enums + structs, so it must come first;
// the two includes below then become no-ops. (Lets engine fn symbols live in cod/*.hpp.)
#include "include/cod/game.hpp"
#include "include/cod/enums.hpp"
#include "include/cod/structs.hpp"

// ── Global-scope type aliases — authoritative defs in T4::engine / T4::dvar ──
using XAssetType           = ::T4::engine::XAssetType;
using XAssetHeader         = ::T4::engine::XAssetHeader;
using XAsset               = ::T4::engine::XAsset;
using XAssetEntry          = ::T4::engine::XAssetEntry;
using XAssetEntryPoolEntry = ::T4::engine::XAssetEntryPoolEntry;
using T4::engine::ASSET_TYPE_MAX;
using XZoneInfo            = ::T4::engine::XZoneInfo;
using XZoneLoadedEntry     = ::T4::engine::XZoneLoadedEntry;
using XZoneQueueEntry      = ::T4::engine::XZoneQueueEntry;
using ZoneFileEntry        = ::T4::engine::ZoneFileEntry;
using PMem_Pool            = ::T4::engine::PMem_Pool;
using cmd_function_s       = ::T4::engine::cmd_function_s;
using ConDrawInputGlob     = ::T4::engine::ConDrawInputGlob;
using scr_localVar_t       = ::T4::engine::scr_localVar_t;
using scr_block_s          = ::T4::engine::scr_block_s;
using sval_u               = ::T4::engine::sval_u;
using scr_entref_t         = ::T4::engine::scr_entref_t;
using vec2_t               = ::T4::engine::vec2_t;
using vec3_t               = ::T4::engine::vec3_t;
using vec4_t               = ::T4::engine::vec4_t;
using dvarType_t           = ::T4::dvar::dvarType_t;
using scriptInstance_t     = ::T4::engine::scriptInstance_t;
using T4::engine::SCRIPTINSTANCE_SERVER;
using T4::engine::SCRIPTINSTANCE_CLIENT;
using T4::engine::SCRIPT_INSTANCE_MAX;

union dvar_value_t
{
	char*	string;
	int		integer;
	float	value;
	bool	boolean;
	bool    enabled;
	float	vec2[2];
	float	vec3[3];
	float	vec4[4];
	BYTE	color[4];
	__int64 integer64;
};

union dvar_maxmin_t
{
	int i;
	float f;
};

typedef struct __declspec(align(4)) dvar_t
{
	const char*       name;        // 0x00
	const char*       description; // 0x04
	unsigned __int16  flags;       // 0x08
	dvarType_t        type;        // 0x0C
	char              modified;
	char              pad2[4];
	dvar_value_t      current;     // 0x10
	dvar_value_t      latched;     // 0x20
	dvar_value_t      defaulta;    // 0x30
	dvar_maxmin_t     min;         // 0x41
	dvar_maxmin_t     max;         // 0x44

	inline bool isEnabled()
	{
		return (this && this->current.boolean);
	}
} dvar_t;

// function pointer typedefs kept at global scope for external call sites
typedef void(__cdecl * CommandCB_t)(void);
typedef void(__cdecl * scr_function_t)(scr_entref_t);

// ═════════════════════════════════════════════════════════════════════════════
// namespace T4 — Engine vanilla functions, pointers, tables, global state
//   Convention: everything here is called directly through the vanilla engine
//   code. Function pointers are initialized with vanilla VAs; asm wrappers
//   expose a cdecl signature over usercall-convention engine entry points.
// ═════════════════════════════════════════════════════════════════════════════
namespace T4
{
	// ── All _t function pointer typedefs (engine + game + dvar) ──────────────
	// Kept at T4:: level so T4.cpp's flat namespace T4 { extern "C" { } } block
	// can reference them without sub-namespace qualification.

	// engine
	typedef const char *(__cdecl * DB_EnumXAssets_t)(XAssetType type, void(__cdecl *func)(XAssetHeader, void *), void *inData, bool includeOverride);
	typedef void(__cdecl * DB_EnumXAssets_FastFile_t)(XAssetType type, void(__cdecl *func)(XAssetHeader, void *), void *inData);
	typedef void(*DB_LoadXAssets_t)(XZoneInfo* data, int count, int sync);
	typedef char* (__cdecl* Sys_BinaryPath_t)();
	typedef void(*DB_InitAssetEntryPool_t)();
	typedef void(*Sys_SyncDatabase_t)();
	typedef void(*DB_PostLoadXZone_t)();
	typedef void(*Sys_WakeDatabase_t)();
	typedef void(*DB_WaitForPendingLoads_t)();
	typedef void(*DB_CheckPendingComplete_t)();
	typedef void(*DB_PreUnloadResources_t)();
	typedef void(*DB_UnloadAllZones_t)();
	typedef void(*DB_CleanupAssetRefs_t)();
	typedef void(*DB_PostUnloadCleanup_t)();
	typedef void(*DB_RemoveZoneEntry_t)(XZoneLoadedEntry* entry);
	typedef void(*DB_ZoneEntryCleanup_t)();
	typedef void(*DB_FreeXZoneMemory_t)();
	typedef void(*CL_BeginRegistration_t)();
	typedef void(*Hunk_BeginRegistration_t)();
	typedef void(*DB_SyncAssets_t)();
	typedef void(*CL_ClearState_t)();
	typedef void(*Hunk_ClearTempMemory_t)(int handle);
	typedef void(*DB_AddZonesToQueue_t)(XZoneInfo* zones, int count);
	typedef void(__cdecl * DB_InUseHandlerDispatch_t)();
	typedef void(__cdecl * DB_PromoteHelper_t)();
	typedef void(__cdecl * DB_XAssetOverridePromoter_t)(void* dstHeader, void* srcHeader, bool isPermZone);
	typedef void(__cdecl * DB_XAssetSetNameHandler_t)(XAssetHeader* header, const char* stringTableEntry);
	typedef void(__cdecl * DB_XAssetFreeHandler_t)(void* pool, void* header);
	typedef void*(__cdecl * DB_XAssetAllocHandler_t)(void* pool);
	typedef void(__cdecl* Com_DvarDump_t)(int channel, int arg);                     // sub_59FE70
	typedef void(__cdecl* NET_RegisterDvars_t)(DWORD arg);                           // sub_677E90
	typedef int(__cdecl* DB_GetXAssetSizeHandler_t)();
	typedef const char *(__cdecl *DB_XAssetGetNameHandler)(XAssetHeader *);
	typedef int(__cdecl* DB_OpenZoneFile_t)(XZoneQueueEntry* entry, int allocFlags);

	// game
	typedef int(__cdecl * AddFunction_t)(scriptInstance_t inst, int func);
	typedef void(__cdecl * EmitMethod_t)(scriptInstance_t inst, sval_u expr, sval_u func_name, sval_u params, sval_u methodSourcePos, bool bStatement, scr_block_s *block);
	typedef void* (*Scr_GetFunction_t)(const char **pName, int *type);
	typedef void* (*CScr_GetFunction_t)(const char **pName, int *type);
	typedef void* (*CScr_GetMethod_t)(const char **pName, int *type);
	typedef int(__cdecl * Actor_GetMethod_t)(const char **pName);
	typedef int(__cdecl * Sentient_GetMethod_t)(const char **pName);
	typedef int(__cdecl * Player_GetMethod_t)(const char **pName);
	typedef int(__cdecl * ScriptEnt_GetMethod_t)(const char **pName);
	typedef int(__cdecl * ScriptVehicle_GetMethod_t)(const char **pName);
	typedef int(__cdecl * HudElem_GetMethod_t)(const char **pName);
	typedef int(__cdecl * BuiltIn_GetMethod_t)(const char **pName, int *type);

	// dvar
	typedef dvar_t* (__cdecl*Dvar_FindMalleableVarT)(const char* name);

	// ═════════════════════════════════════════════════════════════════════════
	// T4::engine — plomberie moteur, globals, tables, wrappers asm
	// ═════════════════════════════════════════════════════════════════════════
	namespace engine
	{
		extern "C"
		{
			// ── Vanilla engine function pointers (non-detoured) ─────────────────────
			// DB_FindXAssetHeader (sub_48DA30) is DETOURED — see T4_Reconstructed::DB_FindXAssetHeader.
			// DB_UnloadZoneAssets (sub_48F340) is DETOURED — see T4_Reconstructed::DB_UnloadZoneAssets.

			// ── Misc engine functions (true names; see addr_mapping.csv) ────────────

			// ── Override-system globals ────────────────────────────────────────────

			// ── Engine state globals ────────────────────────────────────────────────


			// ── Weapon / aim-assist globals ────────────────────────────────────────

			// ── DB load queue (consumed by DB_ProcessZoneQueue / sub_48F260) ──────

			// Vanilla pointer — kept until/unless we reconstruct sub_48EE10.

			// Copy-info deferred-link queue (used by T4_Reconstructed::DB_PushCopyInfo
			// and T4_Reconstructed::DB_FlushCopyInfoQueue — sub_48D720 / sub_48E560).
			//   g_copyInfo[i] = XAssetEntry* enqueued while g_syncValue == 0.
			//   g_copyInfoCount ∈ [0, 0xC00]. Past 0xC00 → Com_Error "g_copyInfo exceeded".

			// ── cmd_* pointers ──────────────────────────────────────────────────────

			// ── fs/dedicated dvar pointer arrays (dvar_t is at file global scope) ──

			// ── db stream globals ───────────────────────────────────────────────────

			// ── Asm/naked wrappers (cdecl bridges over vanilla usercall) ───────────
			extern void Cbuf_AddText(const char* text, int localClientNum);
			extern void FS_AddUserMapDir(const char* dirPath);
			// sub_5F6D00  __usercall: edi=dest, esi=size, [esp+4]=fmt, [esp+8]=val.
			// Equivalent to _snprintf(dest, size, fmt, val).
			extern void Com_sprintf(char* dest, int nBytes, const char* fmt, DWORD val);
		} // extern "C"

		// ── Inline accessors for cmd args ───────────────────────────────────────────
		inline int Cmd_Argc(void)
		{
			return cmd_argc[*cmd_id];
		}

		inline char *Cmd_Argv(int arg)
		{
			if ((unsigned)arg >= cmd_argc[*cmd_id])
			{
				return (char*)"";
			}
			return (char*)(cmd_argv[*cmd_id][arg]);
		}
	} // namespace engine

	// ═════════════════════════════════════════════════════════════════════════
	// T4::game — gameplay + scripting GSC (CG_/G_/BG_/PM_/Scr_/SL_/_GetMethod)
	// ═════════════════════════════════════════════════════════════════════════
	namespace game
	{
		extern "C"
		{
			// ── Asm/naked wrappers ──────────────────────────────────────────────────
			extern double CG_CornerDebugPrint(const char* text, float x, float y, float label_width, char* label, float* color);

			// ── Scr_GetMethod — defined in PatchT4Script.cpp:178 ───────────────────
			extern int Scr_GetMethod(int *type, const char **pName);
		} // extern "C"
	} // namespace game

	// ═════════════════════════════════════════════════════════════════════════
	// T4::dvar — DVar subsystem (types live in cod/enums.hpp + cod/structs.hpp)
	// ═════════════════════════════════════════════════════════════════════════
	namespace dvar
	{
		extern "C"
		{

			// Asm/naked wrappers (cdecl bridges over vanilla usercall)
			extern dvar_t* Dvar_RegisterBool(bool value, const char *dvarName, int flags, const char *description = "");
			extern dvar_t* Dvar_RegisterFloat(const char* dvarName, float defaultValue, float min, float max, int flags, const char* description = "");
			extern dvar_t* Dvar_RegisterInt(int default_value, const char* name, int min, int max, int flags, const char* description = "");
			extern dvar_t* Dvar_RegisterEnum(const char** valueList, int defaultIndex, const char* dvarName, int flags, const char* description);
			extern dvar_t* Dvar_RegisterVec4(const char* dvarName, float x, float y, float z, float w, int flags, const char* description = "");
		} // extern "C"
	} // namespace dvar
} // namespace T4

// ═════════════════════════════════════════════════════════════════════════════
// namespace T4_Reconstructed — C++ reconstructions detoured at vanilla VAs
//   The engine executes our code via DetourFunction. Behavior is faithful to
//   vanilla (tags @faithful / @modified / @new / @wrapper preserved in .cpp).
//   Detours are installed in PatchT4_Override() / PatchT4_Load() / etc.
// ═════════════════════════════════════════════════════════════════════════════
namespace T4_Reconstructed
{
	extern "C"
	{
		// @faithful — sub_48D410
		unsigned int     DB_HashAssetName(int type, const char* name);
		// @faithful — sub_48D3B0
		T4::engine::XAssetEntry*     DB_AllocXAssetEntry(int type, unsigned char zoneIndex);
		// @faithful — sub_48D760 (via T4M::DB_FindXAssetByName_Wrapper)
		T4::engine::XAssetEntry*     DB_FindXAssetByName(int type, const char* name);
		// @faithful — sub_48D7D0 (via T4M::DB_FindDefaultAsset_Wrapper)
		void*            DB_FindDefaultAsset(int type);
		// @faithful — sub_48D860 (full C++; T4M::DB_LinkXAssetEntry_Wrapper bridges __usercall)
		T4::engine::XAssetEntry*     DB_LinkXAssetEntry(int type, const char* name);
		// @faithful (simplified) — sub_48DA30 (+ zoneIndex==0 bypass for T4M)
		void*            DB_FindXAssetHeader(int type, const char* name, bool useDefault, int timeoutMs);
		// @faithful — sub_48DFF0
		T4::engine::XAssetEntry*     DB_LinkXAssetEntryOverrideAware(XAssetEntry* newEntry, int copyData);
		// @faithful — loc_48F4C3 (helper of DB_UnloadZoneAssets)
		void             DB_PromoteOverride(XAssetEntry* main, XAssetEntry* override);
		// @faithful — sub_48F340
		void             DB_UnloadZoneAssets(int zoneFileIndex, bool copyDefaults);
		// @faithful — sub_48D720 (only caller: DB_LinkXAssetEntryOverrideAware)
		void             DB_PushCopyInfo(XAssetEntry* entry);
		// @faithful — sub_48E560 (same flat symbol as T4::engine::DB_CheckPendingComplete
		//             would be used, so the recon uses a different C name).
		void             DB_FlushCopyInfoQueue();
		// @faithful — sub_48F260 (DB worker queue dispatch + "_patch → default" fallback)
		void             DB_ProcessZoneQueue();

		// @faithful — sub_6410F0 (VM video/cin_levels.txt : mapname → nom de .bik)
		void             CL_MapLoading_CalcMovieToPlay(const char* buffer, const char* inMapName, char* outMovieName);
		// @faithful — sub_6EB5C0 (construit le chemin du .bik ; bridge __usercall = T4M::R_Cinematic_BinkOpen_Wrapper)

		// @modified — sub_6D69D0 (R_InitGlobalStructs). 1:1 with vanilla except
		//   it also clears the relocated rgp.sortedMaterials (PatchT4MemoryLimits.cpp).
		void             R_InitGlobalStructs();

		// --- AI limit (PatchT4MAM_ActorLimit.cpp) --------------------------------
		// @modified — sub_4B4CA0 / CoD4 game/actor.cpp Actor_Alloc. 1:1 with vanilla
		//   except the pool is walked up to NEW_MAX_ACTORS instead of a baked 32.
		T4::engine::actor_s*    Actor_Alloc();
		// @modified — sub_566030 / CoD4 game/sentient.cpp Sentient_Alloc. Same deal.
		T4::engine::sentient_s* Sentient_Alloc();
		// @modified — sub_4B52C0 / CoD4 game/actor.cpp G_InitActors, with
		//   Actor_EventListener_Init inlined exactly as vanilla does.
		void                    G_InitActors();
		// @modified - WaW 0x52F000, the setailimit() GSC builtin: same shape as vanilla,
		// but bounded by NEW_MAX_ACTORS and naming that bound in its error message.
		void                    GScr_SetAILimit();

		// --- AI limit phase 8 (PatchT4MAM_ActorSentientInfo.cpp) ------------------
		// @modified — sub_50F3F0 / CoD4 game/g_save.cpp ReadActor. Reached through
		//   T4M::ReadActor_Wrapper (usercall save@eax).
		void                    ReadActor(T4::engine::actor_s* actor, T4::engine::SaveGame* save);
		// --- AI limit phase 9 (PatchT4MAM_CompassActors.cpp) ----------------------
		// @modified — sub_434A80 / CoD4 cgame/cg_compassfriendlies.cpp CG_CompassAddWeaponPingInfo.
		void                    CG_CompassAddWeaponPingInfo(int localClientNum, T4::engine::centity_s* cent, const float* origin, int msec);
		// @modified — sub_434B30 / CoD4 CG_CompassUpdateActorInfo.
		void                    CG_CompassUpdateActorInfo(int localClientNum, int entityIndex);

		// --- AI limit phase 8.2 (PatchT4MAM_SentientInfo_*.cpp) ------------------
		// @modified — sub_4B4650 / CoD4 game/actor.cpp SentientInfo_Copy. Reached through
		//   T4M::SentientInfo_Copy_Wrapper (usercall index@eax, pTo@edx, pFrom@esi).
		void                    SentientInfo_Copy(T4::engine::actor_s* pTo, const T4::engine::actor_s* pFrom, int index);

		// @modified — sub_4B56F0 / CoD4 game/actor.cpp Actor_DissociateSentient. Reached through
		//   T4M::Actor_DissociateSentient_Wrapper (usercall self@ecx, other@eax).
		void                    Actor_DissociateSentient(T4::engine::actor_s* self, T4::engine::sentient_s* other);

		// @modified — sub_4B6870 / CoD4 game/actor.cpp Actor_Pain. cdecl, detoured directly.
		void                    Actor_Pain(T4::engine::gentity_s* self, T4::engine::gentity_s* pAttacker, int iDamage,
		                                   const float* vPoint, int iMod, const float* vDir, int hitLoc, int weaponIdx);

		// @modified — sub_4BB7F0 / CoD4 game/actor.cpp Actor_InFixedNodeExposedCombat. Reached through
		//   T4M::Actor_InFixedNodeExposedCombat_Wrapper (usercall self@ecx -> al).
		bool                    Actor_InFixedNodeExposedCombat(T4::engine::actor_s* self);

		// @modified — sub_4BE5D0 / CoD4 game/actor.cpp Actor_UpdateGoalPos. Reached through
		//   T4M::Actor_UpdateGoalPos_Wrapper (usercall self@ecx). Also called directly by
		//   T4_Reconstructed::Actor_DissociateSentient.
		void                    Actor_UpdateGoalPos(T4::engine::actor_s* self);

		// @modified — sub_4C4170 / CoD4 game/actor_cover.cpp Actor_Cover_CheckWithEnemy. Reached through
		//   T4M::Actor_Cover_CheckWithEnemy_Wrapper (usercall self@eax, 2 stack args, retn 8).
		bool                    Actor_Cover_CheckWithEnemy(T4::engine::actor_s* self, const T4::engine::pathnode_t* node,
		                                                   bool checkEnemyRange);

		// @modified — sub_4DFE70 Actor_UpdateLastEnemySightPos. Via wrapper.
		void                    Actor_UpdateLastEnemySightPos(T4::engine::actor_s* self);

		// @modified — sub_4DF440 Actor_CanSeeEntityEx. stdcall, detoured directly.
		bool __stdcall          Actor_CanSeeEntityEx(T4::engine::actor_s* self, T4::engine::gentity_s* ent, float fovDot, float fMaxDistSqrd);

// sub_4B6DD0 — DETOURED (PatchT4MAM_ActorSentientInfo.cpp)
void Actor_EntInfo(T4::engine::gentity_s* self, float* source);

		// @modified — sub_4C7890 / CoD4 actor_events.cpp Actor_EventPain. Reached through
		//   T4M::Actor_EventPain_Wrapper (usercall pAttacker@eax, self@edi).
		void                    Actor_EventPain(T4::engine::actor_s* self, T4::engine::sentient_s* pAttacker);

		// @modified — sub_4C7930 / CoD4 actor_events.cpp Actor_EventBullet. Reached through
		//   T4M::Actor_EventBullet_Wrapper (usercall originator@edi).
		void                    Actor_EventBullet(T4::engine::actor_s* self, T4::engine::gentity_s* originator,
		                                          const float* vStart, const float* vEnd, int suppression);

		// @modified — sub_4C79A0 / CoD4 actor_events.cpp Actor_ReceivePointEvent. Reached through
		//   T4M::Actor_ReceivePointEvent_Wrapper (usercall eType@eax, originator@ecx).
		void                    Actor_ReceivePointEvent(T4::engine::actor_s* self, T4::engine::gentity_s* originator,
		                                                int eType, const float* vOrigin);

		// @modified — sub_4C7BD0 / CoD4 actor_events.cpp Actor_ReceiveLineEvent. Reached through
		//   T4M::Actor_ReceiveLineEvent_Wrapper (usercall eType@eax, originator@ecx).
		void                    Actor_ReceiveLineEvent(T4::engine::actor_s* self, T4::engine::gentity_s* originator,
		                                               int eType, const float* vStart, const float* vEnd);

		// @modified — sub_4C7DB0 / CoD4 actor_exposed.cpp Actor_Exposed_Combat. Reached through
		//   T4M::Actor_Exposed_Combat_Wrapper (usercall self@esi).
		void                    Actor_Exposed_Combat(T4::engine::actor_s* self);

		// @modified — sub_4D5D60 / CoD4 actor_orientation.cpp Actor_FaceEnemy. Reached through
		//   T4M::Actor_FaceEnemy_Wrapper (usercall self@eax).
		void                    Actor_FaceEnemy(T4::engine::actor_s* self, T4::engine::ai_orient_t* pOrient);

		// @modified — sub_4DEF20 / CoD4 actor_senses.cpp Actor_SightTrace. Plain __stdcall,
		//   detoured directly.
		bool __stdcall          Actor_SightTrace(T4::engine::actor_s* self, const float* start, const float* end,
		                                         int passEntNum);

		// @modified — sub_4DFE10 Actor_UpdateLastKnownPos. Via wrapper.
		void                    Actor_UpdateLastKnownPos(T4::engine::actor_s* self, T4::engine::sentient_s* other);

		// --- AI limit phase 8, group D (actor_senses / actor_orientation) ----------
		// @modified — sub_4D5690 Actor_GetAnglesToLikelyEnemyPath. stdcall, detoured directly.
		bool __stdcall          Actor_GetAnglesToLikelyEnemyPath(T4::engine::actor_s* self);

		// @modified — sub_4DF800 Actor_CanSeeSentient. Via T4M::Actor_CanSeeSentient_Wrapper.
		bool                    Actor_CanSeeSentient(T4::engine::actor_s* self, T4::engine::sentient_s* sentient, int iMaxLatency);

		// @modified — sub_4DF930 Actor_CanSeeEnemyExtended (useClaimedNode folded to 1). Via wrapper.
		bool                    Actor_CanSeeEnemyExtended(T4::engine::actor_s* self);

		// @modified — sub_4DF9D0 Actor_KnowAboutEnemy. Via wrapper.
		bool                    Actor_KnowAboutEnemy(T4::engine::actor_s* self, int hadPath);

		// @modified — sub_4DFC30 Actor_UpdateSight. stdcall, detoured directly.
		void __stdcall          Actor_UpdateSight(T4::engine::actor_s* self);

		// --- AI limit phase 8, groupe E (actor_threat / actor_turret) ---------------
		// @modified — loc_4E31E0 / CoD4 Actor_FlagEnemyUnattackable. Via T4M::Actor_FlagEnemyUnattackable_Wrapper.
		void                    Actor_FlagEnemyUnattackable(T4::engine::actor_s* self);

		// @modified — sub_4E3270 / CoD4 Actor_IsFullyAware. Via T4M::Actor_IsFullyAware_Wrapper.
		int                     Actor_IsFullyAware(T4::engine::actor_s* self, T4::engine::sentient_s* enemy, int isCurrentEnemy);

		// @modified — sub_4E3540 / CoD4 Actor_UpdateSingleThreat. stdcall, detoured directly.
		int  __stdcall          Actor_UpdateSingleThreat(T4::engine::actor_s* self, T4::engine::sentient_s* enemy);

		// @modified — sub_4E3900 / CoD4 Actor_UpdateThreat. stdcall, detoured directly.
		void __stdcall          Actor_UpdateThreat(T4::engine::actor_s* self);

		// @modified — sub_4E3CF0 / CoD4 Actor_CanAttackAll. stdcall, detoured directly.
		void __stdcall          Actor_CanAttackAll(T4::engine::actor_s* self);

		// @modified — 0x4E5060 / CoD4 Actor_Turret_Think. Via T4M::Actor_Turret_Think_Wrapper.
		int                     Actor_Turret_Think(T4::engine::actor_s* self);

		// @modified — sub_56A280 / CoD4 game/turret.cpp turret_think_auto (cdecl, detoured directly).
		int turret_think_auto(T4::engine::gentity_s* self, T4::engine::actor_s* actor);

		// @modified — sub_56AB00 / CoD4 turret_think_manual. Reached through
		//   T4M::turret_think_manual_Wrapper (usercall self@eax).
		int turret_think_manual(T4::engine::gentity_s* self, T4::engine::actor_s* actor);

		// @modified — sub_56B420 / CoD4 turret_canuse_auto (cdecl, detoured directly).
		int turret_canuse_auto(T4::engine::gentity_s* self, T4::engine::actor_s* actor);

		// @modified — sub_56B7A0 / CoD4 turret_canuse_manual (enemy radius 150). Reached through
		//   T4M::turret_canuse_manual_Wrapper (usercall actor@edx).
		int turret_canuse_manual(T4::engine::gentity_s* self, T4::engine::actor_s* actor);

		// @modified — GSC methods (BuiltinMethod, plain __cdecl, no wrapper). sentientInfo via
		//   T4M::Actor_SentientInfo. 0x4DE2E0 "clearenemy", 0x4DEC10 "isknownenemyinradius",
		//   0x566E80 "getclosestenemysqdist".
		void                    ActorCmd_ClearEnemy(scr_entref_t entref);

		void                    ActorCmd_IsKnownEnemyInRadius(scr_entref_t entref);

		void                    SentientCmd_GetClosestEnemySqDist(scr_entref_t entref);

		// @modified — sub_689C60 / CoD4 script/scr_main.cpp Scr_LoadScript. Precache table in static
		//   storage, sized for the raised MAX_PRECACHE_ENTRIES (PatchT4MAM_ScriptPrecache.cpp).
		unsigned int            Scr_LoadScript(const char* file, T4::engine::scriptInstance_t inst);
	} // extern "C"
} // namespace T4_Reconstructed

// ═════════════════════════════════════════════════════════════════════════════
// namespace T4M — T4M-only code
//   Helpers that T4M calls (not detoured), T4M C++ reconstructions with
//   extended behavior, T4M inventions (debug dumps), and naked __usercall
//   wrappers. No vanilla engine code lives here.
// ═════════════════════════════════════════════════════════════════════════════
namespace T4M
{
	extern "C"
	{
		// ── @faithful helpers (not detoured) ───────────────────────────────────
		// Suffix appended to the console version line: " -ai:64" / " -ai:FAILED" /
		// Identifies the loaded DLL and what its AI patch did with it. Never null.
		const char* AiLimitStatusTag();

		// ── AI limit phase 8: per-sentient arrays moved out of actor_s ─────────
		// (PatchT4MAM_ActorSentientInfo.cpp, R&D analysis/actor_sentientinfo_sidetable.md)
		// actor_s::sentientInfo[36] / vis_blockers[36] are indexed by sentient index and
		// overflow past 36. Every vanilla reader/writer is reconstructed to go through these.
		T4::engine::sentient_info_t* Actor_SentientInfo(T4::engine::actor_s* actor, int sentientIndex);
		unsigned short*              Actor_VisBlocker(T4::engine::actor_s* actor, int sentientIndex);
		// Row reset for a freshly allocated / restored actor (vanilla memsets the arrays).
		void                         Actor_SentientInfoReset(T4::engine::actor_s* actor);
		void                         Actor_VisBlockersReset(T4::engine::actor_s* actor);
		// @wrapper — usercall(save@eax, actor@stack) → T4_Reconstructed::ReadActor.
		void                         ReadActor_Wrapper();
		// cg.bgs.actorinfo[index] in the relocated client array (PatchT4MAM_ActorLimit.cpp).
		T4::engine::actorInfo_t*     CgActorInfo(int index);
		// @wrapper — usercall(localClientNum@eax, cent@ecx, origin@edi, msec@stack) → T4_Reconstructed::CG_CompassAddWeaponPingInfo.
		void                         CG_CompassAddWeaponPingInfo_Wrapper();
		// @wrapper — usercall(localClientNum@edi, entityIndex@ecx) → T4_Reconstructed::CG_CompassUpdateActorInfo.
		void                         CG_CompassUpdateActorInfo_Wrapper();

		// ── AI limit phase 8.2 wrappers (PatchT4MAM_SentientInfo_*.cpp) ────────
		// @wrapper — usercall(index@eax, pTo@edx, pFrom@esi) → T4_Reconstructed::SentientInfo_Copy.
		void                         SentientInfo_Copy_Wrapper();

		// @wrapper — usercall(self@ecx, other@eax) → T4_Reconstructed::Actor_DissociateSentient.
		void                         Actor_DissociateSentient_Wrapper();

		// @wrapper — usercall(self@ecx) -> al → T4_Reconstructed::Actor_InFixedNodeExposedCombat.
		void                         Actor_InFixedNodeExposedCombat_Wrapper();

		// @wrapper — usercall(self@ecx) → T4_Reconstructed::Actor_UpdateGoalPos.
		void                         Actor_UpdateGoalPos_Wrapper();

		// @wrapper — usercall(self@eax, node, checkEnemyRange ; retn 8) → T4_Reconstructed::Actor_Cover_CheckWithEnemy.
		void                         Actor_Cover_CheckWithEnemy_Wrapper();

		// @wrapper — usercall bridges to the T4_Reconstructed actor event / sense functions.
		void                         Actor_EventPain_Wrapper();          // pAttacker@eax, self@edi ; retn
		void                         Actor_EventBullet_Wrapper();        // originator@edi ; retn 10h ; keeps ecx
		void                         Actor_ReceivePointEvent_Wrapper();  // eType@eax, originator@ecx ; retn 8
		void                         Actor_ReceiveLineEvent_Wrapper();   // eType@eax, originator@ecx ; retn 0Ch
		void                         Actor_Exposed_Combat_Wrapper();     // self@esi ; retn
		void                         Actor_FaceEnemy_Wrapper();          // self@eax ; retn 4

		// @wrapper — usercall(sentient@eax, self@esi, iMaxLatency@stack), retn 4, keeps ecx.
		void                         Actor_CanSeeSentient_Wrapper();

		// @wrapper — usercall(self@edi), retn.
		void                         Actor_CanSeeEnemyExtended_Wrapper();

		// @wrapper — usercall(self@edi, hadPath@stack), retn 4, keeps ecx.
		void                         Actor_KnowAboutEnemy_Wrapper();

		// @wrapper — usercall(other@esi, self@stack), retn 4.
		void                         Actor_UpdateLastKnownPos_Wrapper();

		// @wrapper — usercall(self@eax), retn, keeps ecx.
		void                         Actor_UpdateLastEnemySightPos_Wrapper();

		// @wrapper — usercall(self@ecx) → T4_Reconstructed::Actor_FlagEnemyUnattackable.
		void                         Actor_FlagEnemyUnattackable_Wrapper();

		// @wrapper — usercall(self@eax, enemy@edi, isCurrentEnemy@stack), retn 4.
		void                         Actor_IsFullyAware_Wrapper();

		// @wrapper — usercall(self@ecx) -> eax.
		void                         Actor_Turret_Think_Wrapper();

		// @wrapper — usercall(self@eax, actor@stack) → T4_Reconstructed::turret_think_manual.
		void                         turret_think_manual_Wrapper();

		// @wrapper — usercall(actor@edx, self@stack) → T4_Reconstructed::turret_canuse_manual.
		void                         turret_canuse_manual_Wrapper();

		void FS_BuildZonePath(char* dst, int mode, const char* mapName);
		bool FS_ZoneFileExists(const char* mapName, int mode);
		int  Q_stricmpn(const char* s1, const char* s2, int maxLen);
		void DB_WriterAcquire();
		void DB_WriterRelease();
		void DB_ReaderAcquire();
		void DB_ReaderRelease();
		void DB_EnumAssetPool(int type, void (__cdecl* callback)(void*, int*), int* pType, int followOverrides);
		void DB_EnumAssetPoolB(int type, void (__cdecl* callback)(void*, int*), int* pType, int followOverrides);

		// ── WeaponDef extension (PatchT4MAM_WeaponDef.cpp) ───────────────────────
		// True if weapDef holds the T4M fields past 0x9AC (weapon-file loader); "none" and fastfile weapons do not.
		bool __cdecl WeaponDef_HasT4MFields(const T4::engine::WeaponDef* weapDef);

		// ── Reload extensions (PatchT4MAM_Reload.cpp) ─────────────────────────
		// Fills absent reloadStartEmpty* fields from their reloadStart* counterparts.
		void __cdecl Reload_ApplyWeaponDefDefaults(T4::engine::WeaponDef* weapDef);
		// @modified — sub_41E860; detoured.
		void __cdecl PM_SetWeaponReloadAddAmmoDelay(T4::engine::playerState_s* ps);
		// Viewmodel chooser branch for the T4M vm-anim codes (lowReady 0x20-0x22,
		// VM_ANIM_RELOAD_START_EMPTY); false = vanilla code, not handled.
		bool __cdecl ViewmodelChooser_CustomSlot(T4::engine::playerState_s* ps, void* weaponHandle);
		// Rounds PM_ReloadClip will still add to the reload in progress (0 once added or out of a reload).
		int __cdecl Reload_PendingAmmoAdd(const T4::engine::playerState_s* ps);

		// ── Anim variants (PatchT4MAM_AnimVariants.cpp) ───────────────────────
		// Resolves animVariantNType to a tree slot and fills the playback-rate times.
		void __cdecl AnimVariants_ApplyWeaponDefDefaults(T4::engine::WeaponDef* weapDef);
		// Natural-rate variant lengths, once the viewmodel tree holds the anims.
		void __cdecl AnimVariants_SetNaturalTimes(T4::engine::WeaponDef* weapDef, void* tree);
		// Reload variant chosen by pmove for this reload, or nullptr.
		const T4::engine::WeaponAnimVariant* __cdecl AnimVariant_ActiveReload(const T4::engine::playerState_s* ps, const T4::engine::WeaponDef* weapDef);
		// Viewmodel chooser branch for variants; false = not handled.
		bool __cdecl AnimVariant_Chooser(T4::engine::playerState_s* ps, void* weaponHandle);
		// Plays a T4M tree slot as a vanilla chooser case does (ADS blend, dedup, play, store);
		// idle = the wait / blend of the idle cases 0 and 1.
		bool __cdecl ViewmodelChooser_PlaySlot(T4::engine::playerState_s* ps, void* weaponHandle, int slot, bool idle);

		// ── Clip hide tags (PatchT4MAM_ClipHideTags.cpp) ──────────────────────
		// View model tags clipHideTag<N> hidden by clip ammo; every frame from the chooser hook.
		void __cdecl ClipHideTags_Apply(const T4::engine::playerState_s* ps, T4::engine::weaponInfo_s* weapInfo);

		// ── Fatal error (PatchT4MAM_SysError.cpp) ─────────────────────────────
		// @modified - sub_5FE8C0; reports through the message box when the console window
		// belongs to another (suspended) thread instead of freezing.
		void __cdecl Sys_Error(const char* fmt, ...);

		// ── Window creation (PatchT4NoBorder.cpp) ─────────────────────────────
		// @modified - sub_6D64F0; r_noborder style, windowed position kept on a monitor.
		bool __cdecl R_CreateWindow(T4::engine::GfxWindowParms* wndParms);

		// ── Project helpers / asset pool utilities ─────────────────────────────
		void*         DB_ReallocXAssetPool(XAssetType type, unsigned int newSize);
		char*         __cdecl DB_GetXAssetTypeName(int type);
		void          __cdecl DB_ListAssetPool(XAssetType type, bool count_only);
		const char*   __cdecl DB_GetXAssetHeaderName(int type, XAssetHeader *header);
		const char*   __cdecl DB_GetXAssetName(XAsset *asset);
		int           __cdecl DB_GetXAssetTypeSize(int type);

		// ── Detour targets (replacements for vanilla bugged functions) ─────────
		// @modified — detour of sub_7AFFC0 (optimised memmove → CRT memcpy fix)
		void* Sys_MemCpyFix(void* dst, void** src, int len);

		extern bool resetFakeIntroSecondValue;
		extern int timeAtMapStart;

		// @modified — detour of sub_44B7E0 (FAKE_INTRO_SECONDS formatter,
		//   uses cl.serverTime instead of vanilla com_frameTime so the value
		//   resets between scenes). Hooked via Key_FormatIntroSeconds_Wrapper.
		void Key_FormatIntroSeconds(const char* argStr, char* outBuf);

		void Key_FormatIntroHourMinSec(const char* argStr, char* outBuf);

		// ── Debug utilities (PatchT4MAM_Override.cpp) — all @new ───────────────
		void DB_DumpOverrideChain(int type, const char* name);
		void DB_DumpHashBucket(unsigned int bucket);
		int  DB_CountActiveEntries();

		// ── Debug utilities (PatchT4MemoryLimits.cpp) — all @new ──────────────
		void VerifyRelocations();       // `verifyrelocs`      — did every claimed .text site move?
		void ValidateAssetEntryPool();  // `validateassetpool` — walk the XAssetEntry free list
		void ListAssetCaps();           // `listassetcaps`     — requested pool size vs reachable cap

		// ── Debug utilities (PatchT4MAM_ScriptStrings.cpp) — @new ─────────────
		void SL_DumpStrings_f();        // `sl_dump`           — every live script string to t4m_sl_dump_<n>.txt

		// ── Debug utilities (PatchT4MAM_BoneLimit.cpp) — @new ─────────────────
		void BoneLimit_PoseAB_f();      // `bonelimit_ab`      — server pose: reconstruction vs vanilla (<= 128 bones)

		// ── Debug utilities (PatchT4MAM_WeaponSling.cpp / PatchT4MAM_HandIK.cpp) — @new ─
		void Sling_Info_f();            // `sling_info`        — detected sling rigs, rigid check, active slings
		void HandIK_Info_f();           // `ik_hand_info`      — guns with tag_ik_hand_left, IK applied, residual
		void Watch_Info_f();            // `watch_info`        — time shown, models with j_watch_* bones

		// ── Debug utilities (PatchT4MAM_StaticModelLimit.cpp) — @new ──────────
		void StaticModelLimit_Info_f(); // `smodel_info`       — static models lit, limit

		// ── DObj pose passes, called by the CG_DObjCalcPose / CG_DObjCalcBone reconstructions
		//    (PatchT4MAM_DObjPose.cpp) under the DObj lock — @new ─────────────────
		struct HandIKJob
		{
			int pass1[8];               // first DObjCalcSkel: wrist chain + tag chain (256-bit bone mask)
			int shoulder, elbow, wrist; // DObj bone indices
			int weaponParent;           // bone the gun hangs on (tag_weapon_right)
			int tag;                    // tag_ik_hand_left
			int gun;                    // stats slot
		};
		// Left-hand IK of actors (plan_ai_left_hand_ik.md): true = DObjCalcSkel(job->pass1),
		// HandIK_Solve, then DObjCalcSkel of the full set.
		bool HandIK_Prepare(const T4::engine::cpose_t* pose, T4::engine::DObj_s* obj, const int* partBits, const int* before, HandIKJob* job);
		void HandIK_Solve(T4::engine::DObj_s* obj, const HandIKJob* job);
		// Weapon sling (plan_weapon_sling_physics.md); `before` = skel bits before the first DObjCalcSkel.
		void Sling_PostSkel(T4::engine::DObj_s* obj, const T4::engine::cpose_t* pose, const int* before);
		// Wristwatch hands of the view model (plan_viewmodel_watch.md).
		void Watch_PostSkel(T4::engine::DObj_s* obj, const T4::engine::cpose_t* pose, const int* before);
		// clipFollowTag of the view weapon turned by its hidden clipHideTag<N>Follow angles (PatchT4MAM_ClipHideTags.cpp).
		void ClipFollow_PostSkel(T4::engine::DObj_s* obj, const T4::engine::cpose_t* pose, const int* before);
		// clipSpinTag of the view weapon turned by the rounds fired from the clip (PatchT4MAM_ClipHideTags.cpp).
		void ClipSpin_PostSkel(T4::engine::DObj_s* obj, const T4::engine::cpose_t* pose, const int* before);
		// Detour target of sub_4571F0 (PatchT4MAM_DObjPose.cpp); partBits holds 8 words above 128 bones.
		T4::engine::DObjAnimMat* __cdecl CG_DObjCalcPose(const T4::engine::cpose_t* pose, T4::engine::DObj_s* obj, int* partBits);

		// ── __usercall → __cdecl wrappers (PatchT4MAM_Override.cpp) — @wrapper ─
		// (naked qualifier only on the definition, not on the declaration)
		void DB_FindDefaultAsset_Wrapper();      // → T4_Reconstructed::DB_FindDefaultAsset
		void DB_FindXAssetByName_Wrapper();      // → T4_Reconstructed::DB_FindXAssetByName
		void DB_LinkXAssetEntry_Wrapper();       // → T4_Reconstructed::DB_LinkXAssetEntry
		void Key_FormatIntroSeconds_Wrapper();   // → T4M::Key_FormatIntroSeconds
		void R_Cinematic_BinkOpen_Wrapper();     // → T4_Reconstructed::R_Cinematic_BinkOpen (sub_6EB5C0, __usercall esi/edi)
		//void CIN_PlayCinematic_Wrapper();      // → T4M::CIN_PlayCinematic (sub_46F170, __usercall name@eax, localClientNum@ecx) — disabled
		void R_CreateWindow_Wrapper();           // → T4M::R_CreateWindow (sub_6D64F0, __usercall esi)

		// ── Project C++ helpers (unprefixed in the legacy convention) ──────────
		int           __cdecl Scr_GetNumParam(scriptInstance_t inst);
		char*         __cdecl SL_ConvertToString(unsigned int stringValue, scriptInstance_t inst);
		void          Cmd_AddCommand(const char *cmd_name, xcommand_t function);
		bool          isZombieMode();
		bool          Com_SessionMode_IsZombiesGame();
		bool          IsReflectionMode();
		void          DoReturn();

		char          R_Cinematic_BinkOpen(const char* filename, char* errText, unsigned int playbackFlags);
		// @modified — sub_46F170: "Treyarch" no longer skipped when fs_game is set. Disabled (PatchT4MAM_Cinematic.cpp).
		//int           CIN_PlayCinematic(int localClientNum, const char* name, int playbackFlags);
	} // extern "C"

	// ─── Script memory tree (PatchT4MAM_ScriptStrings.cpp) ─────────────────────
	// Node size: 24 once the tree is enlarged at init, 12 (vanilla) if the patch refused to apply.
	extern unsigned int mtNodeSize;
	// @new — mt_buffer[inst] + node * mtNodeSize: the vanilla SL_ConvertToString / MT_Alloc arithmetic.
	char* MT_NodePtr(int inst, unsigned int node);

	// ─── Inline helpers (non extern-C; inline mangling OK) ─────────────────────
	// @new — pool ↔ 16-bit index conversion in g_assetEntryPool (stride 0x10).
	inline unsigned short POOL_INDEX(XAssetEntry* e)
	{
		XAssetEntryPoolEntry* pe = reinterpret_cast<XAssetEntryPoolEntry*>(e);
		return static_cast<unsigned short>(pe - T4::engine::g_assetEntryPool);
	}

	inline XAssetEntry* POOL_ENTRY(unsigned short idx)
	{
		return &T4::engine::g_assetEntryPool[idx].entry;
	}

	// Zone priority: read from g_zoneFileNames[zoneIndex].loadOrder
	// (= dword at D04CB0 + zoneIndex * 0x4C + 0x40).
	inline int ZonePriority(unsigned char zoneIndex)
	{
		return T4::engine::g_zoneFileNames[zoneIndex].loadOrder;
	}

	// Header getName via engine table.
	inline const char* GetName(XAssetEntry* e)
	{
		return T4::engine::DB_XAssetGetNameHandlers[e->asset.type](&e->asset.header);
	}

	// getSize via engine table.
	inline int GetSize(int type)
	{
		return T4::engine::DB_GetXAssetSizeHandler[type]();
	}

	// Reload extensions: vm-anim code written to ps->weapAnim for an empty segmented
	// reload start, and the viewmodel tree slot it plays (after lowReady 0x25-0x27).
	constexpr int VM_ANIM_RELOAD_START_EMPTY = 0x23;
	constexpr int VM_SLOT_RELOAD_START_EMPTY = 0x28;

	// Anim variants (plans/plan_weapon_anim_variants.md): variant k plays tree slot
	// VM_SLOT_VARIANT_BASE + k; a reload variant chosen by pmove is the vm-anim code
	// VM_ANIM_VARIANT_BASE + k (weapAnim index is 9 bits). Tree capacity is an imm8.
	constexpr int VM_SLOT_VARIANT_BASE = 0x29;
	constexpr int VM_ANIM_VARIANT_BASE = 0x40;
	constexpr int VM_SLOT_COUNT        = VM_SLOT_VARIANT_BASE + T4::engine::WEAPON_ANIM_VARIANT_COUNT;
	static_assert(VM_SLOT_COUNT <= 0x7F && VM_ANIM_VARIANT_BASE + T4::engine::WEAPON_ANIM_VARIANT_COUNT <= 0x1FF, "vm slot / code range");

	// ── Bones per DObj 128 -> 200 (plans/plan_bone_limit_assembly_increase.md) — @new ──
	// Bone masks are 256 bits: words 0-3 stay in DObj_s, words 4-7 live in DObjExt.
	// Words 4-7 are only touched when the DObj has more than 128 bones.
	constexpr int DOBJ_MAX_BONES = 200;

	struct DObjExt
	{
		unsigned int anim[4];
		unsigned int control[4];
		unsigned int skel[4];
		unsigned int hide[4];
		unsigned int dup[4];       // duplicate (melded) bones; low half = duplicateParts header
		unsigned short entnum;     // set at creation: hide[] survives DObjArchive / DObjUnarchive of the same DObj only
		T4::engine::XModel** models;
		int skelTimeStamp;         // anim / control / skel are valid for this (skel.timeStamp, skel.mat) only
		T4::engine::DObjAnimMat* skelMat;
	};

	DObjExt* DObjExtOf(const T4::engine::DObj_s* obj);
	// Same, with anim / control / skel cleared when the vanilla code reset obj->skel since.
	DObjExt* DObjSkelExt(const T4::engine::DObj_s* obj);
	// The 8 words of skel.partBits.skel (words 4-7 zero at 128 bones or less).
	void DObjSkelBits(const T4::engine::DObj_s* obj, int* out);

	inline int DObjMaskWords(const T4::engine::DObj_s* obj)
	{
		return obj->numBones > 128 ? 8 : 4;
	}

	inline unsigned int* MaskWord(unsigned int* lo, unsigned int* hi, int bone)
	{
		return (bone >> 5) < 4 ? &lo[bone >> 5] : &hi[(bone >> 5) - 4];
	}

	inline bool MaskTest(const unsigned int* lo, const unsigned int* hi, int bone)
	{
		const unsigned int w = (bone >> 5) < 4 ? lo[bone >> 5] : hi[(bone >> 5) - 4];
		return (w & (0x80000000u >> (bone & 31))) != 0;
	}

	inline void MaskSet(unsigned int* lo, unsigned int* hi, int bone)
	{
		*MaskWord(lo, hi, bone) |= 0x80000000u >> (bone & 31);
	}

	// Vanilla callers hold int partBits[4]: words 0-3 copied, words 4-7 = every bone 128+ of the DObj.
	inline void DObjWidenPartBits(const T4::engine::DObj_s* obj, const int* in4, int* out8)
	{
		for (int i = 0; i < 4; ++i)
			out8[i] = in4[i];
		for (int i = 4; i < 8; ++i)
		{
			const int n = obj->numBones - i * 32;
			out8[i] = n >= 32 ? -1 : n > 0 ? static_cast<int>(0xFFFFFFFFu << (32 - n)) : 0;
		}
	}
} // namespace T4M

#define retptr (uintptr_t)&T4M::DoReturn

namespace Dvars 
{
	namespace Functions 
	{
		dvar_t* Dvar_FindVar(const char* name);
	}
}

// Installation (called by Sys_RunInit). Installs the active detours.
void PatchT4_Override();

// PatchT4MAM_ModelIndex.cpp: model name table, repointed by the config-string flip.
extern "C" unsigned short* g_modelHashTbl;
extern "C" int g_maxModels;

extern bool IsUsingVulkan;
// I don't know what i am doing episode 9999, but there is a problem of order execution and the value of IsUsingVulkan is not correctly saved
// so for now a dirty fix how i like them as usual (that's false)
static bool AlreadySaidPopupNoVulkan = false;

extern dvar_t* censored_ver;
extern dvar_t* loadout_preset_usa;
extern dvar_t* loadout_preset_rus;
extern dvar_t* con_external;
extern dvar_t* enable_scoreboard;
extern dvar_t* disable_intro;
extern dvar_t* vulkan;
// Tweak switch Mode
extern dvar_t* is_watching_for_switch_mode_input;
extern dvar_t* switch_mode_input_pressed;
// AI limit expansion (PatchT4MAM_ActorLimit.cpp, PatchT4MAM_ActorSentientInfo.cpp)
#define VANILLA_MAX_ACTORS    32
#define VANILLA_MAX_SENTIENTS 36
#define NEW_MAX_ACTORS        64
#define SP_MAX_CLIENTS        4                                  // dword_18F6DC0
#define NEW_MAX_SENTIENTS     (NEW_MAX_ACTORS + SP_MAX_CLIENTS)
void PatchT4MAM_ActorSentientInfo();   // called by PatchT4MAM_ActorLimit once the pools grew
void PatchT4MAM_CompassActors();       // called by PatchT4MAM_ActorLimit once the pools grew
void PatchT4MAM_SentientInfo_Actor();
void PatchT4MAM_SentientInfo_EntInfo();
void PatchT4MAM_SentientInfo_Events();
void PatchT4MAM_SentientInfo_Senses();
void PatchT4MAM_SentientInfo_Threat();
void PatchT4MAM_SentientInfo_Turret();
void PatchT4MAM_SentientInfo_ScriptCmd();
extern dvar_t* ai_max_actors;
extern dvar_t* ai_ring_watch;
extern dvar_t* ai_sentinel_check;
// Friendly-name overlay — health-based coloring (PatchT4MAM_FriendOverlay.cpp)
extern dvar_t* friendlyNameHealthColorAll;
extern dvar_t* friendlyNameHealthColorPow;
extern dvar_t* friendlyNameHealthColorRedAt;
// Ramp stops, evenly spaced over [friendlyNameHealthColorRedAt, 100%] — NOT the
// health percentages the names suggest. 100% is the snapshot of
// friendlyNameFontColor, not a dvar.
extern dvar_t* friendlyNameHealthColor75;
extern dvar_t* friendlyNameHealthColor50;
extern dvar_t* friendlyNameHealthColor25;
extern dvar_t* friendlyNameHealthColor0;
// Simulated weapon sling (PatchT4MAM_WeaponSling.cpp)
extern dvar_t* sling_enable;
extern dvar_t* sling_gravity;
extern dvar_t* sling_damping;
extern dvar_t* sling_stiffness;
extern dvar_t* sling_iterations;
extern dvar_t* sling_resetDist;
extern dvar_t* sling_collide;
extern dvar_t* sling_vmInertia;
extern dvar_t* sling_vmStiffness;
// cg_thirdPerson 3 shoulder camera (PatchT4MAM_ThirdPerson.cpp)
extern dvar_t* cg_thirdPersonShoulderRange;
extern dvar_t* cg_thirdPersonShoulderSide;
extern dvar_t* cg_thirdPersonShoulderUp;
// Wristwatch of the view model (PatchT4MAM_ViewWatch.cpp)
extern dvar_t* watch_clock;
extern dvar_t* watch_beat;
// Use radius of usable entities (PatchT4MAM_UseRadius.cpp)
extern dvar_t* trigger_useRadius;
// Left-hand IK of actors (PatchT4MAM_HandIK.cpp)
extern dvar_t* ik_hand_enable;
extern dvar_t* ik_hand_rFull;
extern dvar_t* ik_hand_rZero;
extern dvar_t* ik_hand_xZero;
extern dvar_t* ik_hand_xFull;
extern dvar_t* ik_hand_slide;
extern dvar_t* ik_hand_tagRotX;
extern dvar_t* ik_hand_tagRotY;
extern dvar_t* ik_hand_tagRotZ;
// AI turret observation logs (PatchT4MAM_SentientInfo_Turret.cpp)
extern dvar_t* turret_debug;
// Clip hide effect / sound observation logs (PatchT4MAM_ClipHideTags.cpp)
extern dvar_t* clipHide_debug;
extern dvar_t* clipHide_debugTest;
extern dvar_t* fx_drawModelsWithViewModel;

#define CONFIG_FILE_LOCATION ".\\T4M-MAM.conf"
#define IS_BETA
#ifdef IS_BETA
#define DEFAULT_CONFIG_FILE_HEADER "// " SHORTVERSION_CONFIG_BETA_STR "  Config File"
#else
#define DEFAULT_CONFIG_FILE_HEADER "// " SHORTVERSION_CONFIG_STR "  Config File"
#endif

#define DEFAULT_CONFIG_FILE "// " DEFAULT_CONFIG_FILE_HEADER "\n\
// If you experience problem with the game like suttering, crash, vertex corruption etc\n\
// Its advise to enable Vulkan, however it's only recommand for Windows 10 and bove\n\
// You can enable it too on older version of Windows but be aware that your graphical card may be not compatible\n\
// since it need a Vulkan 1.3 capable driver and graphical card\n\
// Min Driver version need for the version of the vulkan driver bundled :\n\
// NVIDIA 510.47.03\n\
// AMD 22.0\n\
// Intel 22.0\n\
\n\
[Version] // Do not modify this, you can lost your custom parameter if modified \n\
Number = " TO_STRING(INTERNAL_VERSION_NUMBER) "\n\
[Options]\n\
EnableVulkan = 0\n\
[Fixes]\n\
UseFixedXAudio = 1"
