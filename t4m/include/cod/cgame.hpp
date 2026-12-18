#pragma once

// Client-side gameplay functions (HUD, viewmodel). T4::game per the namespace bucketing rule.

namespace T4
{
	namespace game
	{
		// WaW sub_437F40 — CG_Draw2D (sub_4388A0) calls it before its cg_drawHUD / hud_drawHUD test.
		WEAK engine::symbol<void(int localClientNum)> CG_DrawFriendOverlay{ "CG_DrawFriendOverlay" };

		// WaW sub_42B710 / sub_42B850 / sub_42B990 / sub_42BB00 — usercall(weapIdx@eax, base@ecx,
		// cgameGlob@stack, weapDef@stack, color@stack) ; caller cleans. The clip count is read from
		// bg_weaponDefs[weapIdx], the capacity from the weapDef argument.
		inline void DrawClipAmmo_Usercall(void* fn, engine::cg_s* cgameGlob, const float* base,
			unsigned int weapIdx, const engine::WeaponDef* weapDef, const float* color)
		{
			__asm
			{
				push color
				push weapDef
				push cgameGlob
				mov  eax, weapIdx
				mov  ecx, base
				call fn
				add  esp, 0Ch
			}
		}

		inline void DrawClipAmmoMagazine(engine::cg_s* cgameGlob, const float* base, unsigned int weapIdx, const engine::WeaponDef* weapDef, const float* color)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("DrawClipAmmoMagazine"));
			DrawClipAmmo_Usercall(fn, cgameGlob, base, weapIdx, weapDef, color);
		}

		inline void DrawClipAmmoShortMagazine(engine::cg_s* cgameGlob, const float* base, unsigned int weapIdx, const engine::WeaponDef* weapDef, const float* color)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("DrawClipAmmoShortMagazine"));
			DrawClipAmmo_Usercall(fn, cgameGlob, base, weapIdx, weapDef, color);
		}

		inline void DrawClipAmmoShotgunShells(engine::cg_s* cgameGlob, const float* base, unsigned int weapIdx, const engine::WeaponDef* weapDef, const float* color)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("DrawClipAmmoShotgunShells"));
			DrawClipAmmo_Usercall(fn, cgameGlob, base, weapIdx, weapDef, color);
		}

		inline void DrawClipAmmoRockets(engine::cg_s* cgameGlob, const float* base, unsigned int weapIdx, const engine::WeaponDef* weapDef, const float* color)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("DrawClipAmmoRockets"));
			DrawClipAmmo_Usercall(fn, cgameGlob, base, weapIdx, weapDef, color);
		}

		// WaW sub_42BC40 — usercall(base@eax, cgameGlob@ecx, weapIdx@stack, weapDef@stack, color@stack) ; caller cleans
		inline void DrawClipAmmoBeltfed(engine::cg_s* cgameGlob, const float* base, unsigned int weapIdx, const engine::WeaponDef* weapDef, const float* color)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("DrawClipAmmoBeltfed"));
			__asm
			{
				push color
				push weapDef
				push weapIdx
				mov  eax, base
				mov  ecx, cgameGlob
				call fn
				add  esp, 0Ch
			}
		}

		// WaW sub_464200 — usercall(tree@eax, frac@stack, slot@stack) ; caller cleans
		inline void CG_ViewmodelAnim_AdsBlend(void* tree, float frac, int slot)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("CG_ViewmodelAnim_AdsBlend"));
			__asm
			{
				push slot
				push frac
				mov  eax, tree
				call fn
				add  esp, 8
			}
		}

		// WaW sub_464080 — usercall(slot@eax, weapIdx@ecx, tree@stack, blend@stack) ; caller cleans
		inline void CG_ViewmodelAnim_SetSlotBlend(int slot, unsigned int weapIdx, void* tree, float blend)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("CG_ViewmodelAnim_SetSlotBlend"));
			__asm
			{
				push blend
				push tree
				mov  eax, slot
				mov  ecx, weapIdx
				call fn
				add  esp, 8
			}
		}

		// WaW sub_60F680 — usercall(anims@ecx, slot@edx) -> al ; the chooser's idle case waits while it is false
		inline bool CG_ViewmodelAnim_SlotSettled(void* anims, int slot)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("CG_ViewmodelAnim_SlotSettled"));
			bool settled;
			__asm
			{
				mov  ecx, anims
				mov  edx, slot
				call fn
				mov  settled, al
			}
			return settled;
		}

		// WaW sub_662FF0 — usercall(localClientNum@edx, entnum@ecx, aliasList@stack) -> eax ; caller cleans.
		// Returns the sound handle of sub_663250, -1 when nothing was started.
		inline int CG_PlayEntitySoundAlias(int localClientNum, int entnum, engine::snd_alias_list_t* aliasList)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("CG_PlayEntitySoundAlias"));
			int handle;
			__asm
			{
				push aliasList
				mov  edx, localClientNum
				mov  ecx, entnum
				call fn
				add  esp, 4
				mov  handle, eax
			}
			return handle;
		}

		// Client DObj handle of a weapon's view model (sub_46A5B0, sub_46EEC0: weapon index + 0x800).
		constexpr int CG_VIEW_WEAPON_DOBJ_BASE = 0x800;

		// WaW sub_448330 — usercall(localClientNum@edi, dobjHandle@esi, boneName@edx, fx@stack) ; caller cleans 4.
		// Bone 0xFF when the client DObj or the bone is missing.
		inline void CG_PlayBoltedEffect(int localClientNum, const engine::FxEffectDef* fx, int dobjHandle, unsigned int boneName)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("CG_PlayBoltedEffect"));
			__asm
			{
				push fx
				mov  edi, localClientNum
				mov  esi, dobjHandle
				mov  edx, boneName
				call fn
				add  esp, 4
			}
		}

		// WaW sub_663090 — usercall(entnum@ecx, aliasList@edx, localClientNum@stack) ; caller cleans
		inline void CG_StopEntitySoundAlias(int localClientNum, int entnum, engine::snd_alias_list_t* aliasList)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("CG_StopEntitySoundAlias"));
			__asm
			{
				push localClientNum
				mov  ecx, entnum
				mov  edx, aliasList
				call fn
				add  esp, 4
			}
		}

		// WaW sub_457080 — usercall(pose@eax, obj@stack, partBits@stack) ; caller cleans 8.
		inline void CG_DoControllers(const engine::cpose_t* pose, const engine::DObj_s* obj, int* partBits)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("CG_DoControllers"));
			__asm
			{
				push partBits
				push obj
				mov  eax, pose
				call fn
				add  esp, 8
			}
		}

		// WaW sub_468A00 — usercall(localClientNum@eax, ps@stack, origin@stack) -> al ; caller cleans 8.
		// Eye of the player as the server fires from it (turret tag_player, vehicle, else sub_4114D0).
		inline bool CG_GetPlayerViewOrigin(int localClientNum, const engine::playerState_s* ps, float* origin)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("CG_GetPlayerViewOrigin"));
			bool result;
			__asm
			{
				push origin
				push ps
				mov  eax, localClientNum
				call fn
				add  esp, 8
				mov  result, al
			}
			return result;
		}

		// WaW sub_46D5B0 — usercall(results@edi, maxs@eax, start, mins, end, skipNumber, contentMask, a6, a7, a8,
		// 0, 0) ; caller cleans 0x28. Camera trace sub_42F220: mins unk_84BDB0 = -4, maxs unk_84BDBC = +4.
		// a6..a8: (1, 1, shooter is a player) in the client bullet trace sub_467B60, (0, 0, 0) in sub_42F220.
		inline void CG_Trace(engine::trace_t* results, const float* traceStart, const float* mins, const float* maxs,
			const float* traceEnd, int skipNumber, int contentMask, int a6, int a7, int a8)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("CG_Trace"));
			__asm
			{
				push 0
				push 0
				push a8
				push a7
				push a6
				push contentMask
				push skipNumber
				push traceEnd
				push mins
				push traceStart
				mov  eax, maxs
				mov  edi, results
				call fn
				add  esp, 28h
			}
		}

		// WaW sub_42B580 — usercall(weapDef@edx) -> eax ; 0 when the alt weapon also uses AltWeapon
		inline unsigned int GetWeaponAltIndex(const engine::WeaponDef* weapDef)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("GetWeaponAltIndex"));
			unsigned int result;
			__asm
			{
				mov  edx, weapDef
				call fn
				mov  result, eax
			}
			return result;
		}
	}
}
