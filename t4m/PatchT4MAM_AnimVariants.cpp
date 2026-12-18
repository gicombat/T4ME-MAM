// Weapon anim variants (plans/plan_weapon_anim_variants.md) - weapon fields animVariant<1..16>*:
//   Type     weapon anim field varied ("reloadAnim", "fireAnim", ...), Anim the xanim played instead,
//   Chance   percent (matching variants share 100; what is left plays the weapon's own anim),
//   AmmoMin / AmmoMax  clip ammo when the anim starts (AmmoMax -1 = no maximum),
//   Time     length the anim is scaled to (0 = the weapon's time for that anim),
//   AddTime / AmmoAdd  reloads only (0 = the weapon's); AmmoAdd below the clip size needs that much in reserve,
//   Fallback picked only when no other variant of the anim matches.
// Reload / reload-empty variants are chosen by pmove (state length, add time, ammo added) and
// sent as vm-anim code VM_ANIM_VARIANT_BASE + k; every other anim is chosen by the viewmodel
// chooser and keeps the weapon's state length.
#include "StdInc.h"
#include "t4_headers.h"
#include "T4.h"
#include "MemoryMgr.h"
#include <cstring>

using namespace T4::engine;
using namespace T4::game;

namespace
{
	// Weapon-file anim field of each viewmodel tree slot (WeaponDef + 0x50 + 4 * slot), read from
	// the parser table off_8DDF48. 0x21 / 0x22 (ADS up / down) always blend: not variable.
	const char* const k_slotFields[0x21] =
	{
		nullptr, "idleAnim", "emptyIdleAnim", "fireAnim", "holdFireAnim", "lastShotAnim", "rechamberAnim",
		"meleeAnim", "meleeChargeAnim", "reloadAnim", "reloadEmptyAnim", "reloadStartAnim", "reloadEndAnim",
		"raiseAnim", "firstRaiseAnim", "dropAnim", "altRaiseAnim", "altDropAnim", "quickRaiseAnim",
		"quickDropAnim", "emptyRaiseAnim", "emptyDropAnim", "sprintInAnim", "sprintLoopAnim", "sprintOutAnim",
		"deployAnim", "breakdownAnim", "detonateAnim", "nightVisionWearAnim", "nightVisionRemoveAnim",
		"adsFireAnim", "adsLastShotAnim", "adsRechamberAnim",
	};

	// sub_4643A0 jump table: vm-anim code -> tree slot (codes 0/1, 23-25 resolved in BaseSlot).
	const int k_codeSlot[0x20] =
	{
		1, 1, 3, 5, 6, 0x1E, 0x1F, 0x20, 7, 8, 0xF, 0xD, 0xE, 9, 0xA, 0xB,
		0xC, 0x11, 0x10, 0x13, 0x12, 0x15, 0x14, 0x16, 0x17, 0x18, 4, 0x1B, 0x1C, 0x1D, 0x19, 0x1A,
	};

	constexpr int SLOT_IDLE = 1;
	constexpr int SLOT_EMPTY_IDLE = 2;
	constexpr int SLOT_MELEE = 7;
	constexpr int SLOT_MELEE_CHARGE = 8;
	constexpr int SLOT_RELOAD = 9;
	constexpr int SLOT_RELOAD_EMPTY = 0xA;

	int Rand()
	{
		return ((int(__cdecl*)())T4::engine::p_rand)();
	}

	bool Authored(const char* s)
	{
		return s && *s;
	}

	// Slot sub_4643A0 plays for a vanilla vm-anim code; 0 = plays nothing.
	int BaseSlot(int code, const WeaponDef* weapDef, int clip)
	{
		switch (code)
		{
		case 0:
		case 1:
			return clip ? SLOT_IDLE : SLOT_EMPTY_IDLE;
		case 23:
			return Authored(weapDef->ssprintInAnim) ? 0x16 : 0;
		case 24:
			if (Authored(weapDef->ssprintInAnim))
				return 0x17;
			return clip ? SLOT_IDLE : SLOT_EMPTY_IDLE;
		case 25:
			return Authored(weapDef->ssprintOutAnim) ? 0x18 : 0;
		default:
			return k_codeSlot[code];
		}
	}

	// Variant index for this slot and clip ammo, -1 = the weapon's own anim. Fallback variants are only
	// considered when no other one matches. reserve >= 0 (reloads): a variant adding AmmoAdd rounds, less than
	// a full clip, needs them in reserve.
	int Pick(const WeaponDef* weapDef, int slot, int clip, int reserve)
	{
		if (!T4M::WeaponDef_HasT4MFields(weapDef))
			return -1;
		for (int fallback = 0; fallback < 2; ++fallback)
		{
			int candidates[WEAPON_ANIM_VARIANT_COUNT];
			int count = 0;
			int total = 0;
			for (int k = 0; k < WEAPON_ANIM_VARIANT_COUNT; ++k)
			{
				const WeaponAnimVariant& v = weapDef->animVariants[k];
				if (v.slot != slot || v.chance <= 0 || clip < v.ammoMin || (v.ammoMax >= 0 && clip > v.ammoMax))
					continue;
				if ((v.fallback != 0) != (fallback != 0))
					continue;
				if (reserve >= 0 && v.ammoAdd > 0 && v.ammoAdd < BG_GetClipSize(weapDef) && reserve < v.ammoAdd)
					continue;
				candidates[count++] = k;
				total += v.chance;
			}
			if (!count)
				continue;

			int r = Rand() % (total > 100 ? total : 100);
			for (int i = 0; i < count; ++i)
			{
				r -= weapDef->animVariants[candidates[i]].chance;
				if (r < 0)
					return candidates[i];
			}
			return -1;
		}
		return -1;
	}

	bool HasVariants(const WeaponDef* weapDef)
	{
		if (!T4M::WeaponDef_HasT4MFields(weapDef))
			return false;
		for (int k = 0; k < WEAPON_ANIM_VARIANT_COUNT; ++k)
			if (weapDef->animVariants[k].slot)
				return true;
		return false;
	}

	// Inlined by vanilla as BG_AddPredictableEventToPlayerstate(event, eventParm, ps).
	void AddPlayerEvent(playerState_s* ps, int event, unsigned int eventParm)
	{
		ps->events[ps->eventSequence & 3] = event;
		ps->eventParms[ps->eventSequence & 3] = eventParm;
		ps->eventSequence = (ps->eventSequence + 1) & 0xFF;
	}
}

namespace T4M
{
	// @new — from the BG_RegisterWeapon hook. Natural-rate lengths come later, with the tree.
	extern "C" void __cdecl AnimVariants_ApplyWeaponDefDefaults(WeaponDef* weapDef)
	{
		if (!weapDef)
			return;

		const int* rateTable = (const int*)T4M::GetAddress("viewmodelAnimSlotOffsetTable");   // vanilla slot -> time field
		for (int k = 0; k < WEAPON_ANIM_VARIANT_COUNT; ++k)
		{
			WeaponAnimVariant& v = weapDef->animVariants[k];
			v.slot = 0;
			v.rateTime = 0;
			if (!Authored(v.type) || !Authored(v.anim))
				continue;

			for (int s = 1; s <= 0x20; ++s)
			{
				if (!_stricmp(v.type, k_slotFields[s]))
				{
					v.slot = s;
					break;
				}
			}
			if (!v.slot)
				continue;

			const int field = rateTable[v.slot];
			if (v.time)
				v.rateTime = v.time;
			else if (field >= 0)
				v.rateTime = *(const int*)((const char*)weapDef + field);
		}
	}

	// @new — from the viewmodel tree extend hook. Variants of a natural-rate anim without Time are
	// scaled to their own length, as sub_464080 computes it (rate 1).
	extern "C" void __cdecl AnimVariants_SetNaturalTimes(WeaponDef* weapDef, void* tree)
	{
		const XAnim_s* anims = (const XAnim_s*)tree;
		const int* rateTable = (const int*)T4M::GetAddress("viewmodelAnimSlotOffsetTable");
		for (int k = 0; k < WEAPON_ANIM_VARIANT_COUNT; ++k)
		{
			WeaponAnimVariant& v = weapDef->animVariants[k];
			if (!v.slot || v.time || rateTable[v.slot] >= 0)
				continue;

			const XAnimParts* parts = reinterpret_cast<const XAnimParent_u*>(&anims->entries[VM_SLOT_VARIANT_BASE + k].animParent)->parts;
			if (parts && parts->framerate > 0.0f)
				v.rateTime = (int)((float)parts->numframes / parts->framerate * 1000.0f);
		}
	}

	extern "C" const WeaponAnimVariant* __cdecl AnimVariant_ActiveReload(const playerState_s* ps, const WeaponDef* weapDef)
	{
		if (ps->weaponstate != WEAPON_RELOADING && ps->weaponstate != WEAPON_RELOADING_INTERUPT)
			return nullptr;

		const int k = (ps->weapAnim & ~0x200) - VM_ANIM_VARIANT_BASE;
		if (k < 0 || k >= WEAPON_ANIM_VARIANT_COUNT || !WeaponDef_HasT4MFields(weapDef))
			return nullptr;

		const WeaponAnimVariant* v = &weapDef->animVariants[k];
		return (v->slot == SLOT_RELOAD || v->slot == SLOT_RELOAD_EMPTY) ? v : nullptr;
	}

	// @modified — chunk 0x41E940 (PM_SetReloadingState; CSV key PM_Weapon_ReloadFinalize), shared by
	// sub_41EA30 / sub_41F630 / sub_41F780. Picks a reload variant. DETOURED — do not call directly.
	extern "C" void __cdecl PM_Weapon_ReloadFinalize(playerState_s* ps)
	{
		const WeaponDef* weapDef = bg_weaponDefs[ps->weapon];
		if (weapDef->unlimitedAmmo)
			return;

		const int clip = ps->ammoclip[weapDef->iClipIndex];
		const bool empty = !clip && !weapDef->weapType;
		int time = empty ? weapDef->iReloadEmptyTime : weapDef->iReloadTime;

		if (ps->pm_type < 8)
		{
			int anim = empty ? 0x0E : 0x0D;
			const int k = Pick(weapDef, empty ? SLOT_RELOAD_EMPTY : SLOT_RELOAD, clip, ps->ammo[weapDef->iAmmoIndex]);
			if (k >= 0)
			{
				anim = VM_ANIM_VARIANT_BASE + k;
				if (weapDef->animVariants[k].time)
					time = weapDef->animVariants[k].time;
			}
			ps->weapAnim = (~ps->weapAnim & 0x200) | anim;
		}

		ps->weaponTime = time;
		AddPlayerEvent(ps, empty ? EV_RELOAD_FROM_EMPTY : EV_RELOAD, 0);
		ps->weaponstate = ps->weaponstate == WEAPON_RELOAD_START_INTERUPT ? WEAPON_RELOADING_INTERUPT : WEAPON_RELOADING;
		PM_SetWeaponReloadAddAmmoDelay(ps);   // sub_41E860, detoured to the T4M version
	}

	// @wrapper — usercall(ps@eax), entered by call or by the tail jumps of its three parents
	__declspec(naked) void PM_Weapon_ReloadFinalize_Wrapper()
	{
		__asm
		{
			push eax
			call PM_Weapon_ReloadFinalize
			add  esp, 4
			retn
		}
	}

	// @new — in front of the vanilla chooser: a variant of the anim the vm-anim code plays.
	// Reloads are pmove's (vm-anim codes VM_ANIM_VARIANT_BASE + k); sub_464080 plays melee slots
	// 7 / 8 as 0x23 / 0x24 when bit 31 of its flags word is set: those keep the vanilla path.
	extern "C" bool __cdecl AnimVariant_Chooser(playerState_s* ps, void* weaponHandle)
	{
		const int code = ps->weapAnim & ~0x200;
		if (code >= 0x20)
			return false;

		const unsigned int weapIdx = (ps->weapFlags & 2) ? ps->offHandIndex : ps->weapon;
		const WeaponDef* weapDef = bg_weaponDefs[weapIdx];
		if (!HasVariants(weapDef))
			return false;

		static int pickedAnim = -1;
		static unsigned int pickedWeapon = 0;
		static int pickedSlot = 0;
		if (ps->weapAnim != pickedAnim || weapIdx != pickedWeapon)
		{
			pickedAnim = ps->weapAnim;
			pickedWeapon = weapIdx;
			pickedSlot = 0;

			const int clip = ps->ammoclip[weapDef->iClipIndex];
			const int slot = BaseSlot(code, weapDef, clip);
			const bool meleeSwap = (slot == SLOT_MELEE || slot == SLOT_MELEE_CHARGE) && *cg_viewmodelAnimFlags.get() < 0;
			if (slot && slot != SLOT_RELOAD && slot != SLOT_RELOAD_EMPTY && !meleeSwap)
			{
				const int k = Pick(weapDef, slot, clip, -1);
				if (k >= 0)
					pickedSlot = VM_SLOT_VARIANT_BASE + k;
			}
		}

		if (!pickedSlot)
			return false;
		return ViewmodelChooser_PlaySlot(ps, weaponHandle, pickedSlot, code <= 1);
	}
}

void PatchT4MAM_AnimVariants()
{
	Detours::X86::DetourFunction(T4M::GetAddress("PM_Weapon_ReloadFinalize"), (uintptr_t)&T4M::PM_Weapon_ReloadFinalize_Wrapper, Detours::X86Option::USE_JUMP);
}
