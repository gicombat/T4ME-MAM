// Alt-mode weapons (altWeapon / inventoryType altmode) — analysis/weapon_altmode_RE.md
//
//   Shared ammo        : a base weapon and its altmode variant on the same ammoName (fire
//                        select) count once in the ammo cap, through the base's maxAmmo, and
//                        dropping the weapon keeps its reserve.
//   altModeInHandOnly  : on any weapon of an alt chain, the d-pad alt-mode slot (icon and key)
//                        only targets that chain while it is in hand.
//
// Every function here is a vanilla reconstruction with @modified branches, detoured at the
// vanilla entry so all callers go through it. Stock weapons never share ammo inside an alt
// chain and carry no altModeInHandOnly, so they behave exactly as vanilla.

#include "StdInc.h"
#include "T4.h"

using namespace T4::engine;

namespace
{
	bool IsBitSet(const unsigned int* bits, unsigned int index)
	{
		return (bits[(int)index >> 5] & (1u << (index & 0x1F))) != 0;
	}

	void ClearBit(unsigned int* bits, unsigned int index)
	{
		bits[(int)index >> 5] &= ~(1u << (index & 0x1F));
	}

	// @new — first non-altmode weapon of the chain; 0 for a chain made only of altmodes.
	unsigned int AltChainBase(unsigned int weaponIndex)
	{
		const unsigned int lastWeapon = *bg_numWeapons.get();
		unsigned int cur = weaponIndex;
		for (unsigned int steps = 0; cur && steps <= lastWeapon; ++steps)
		{
			if (bg_weaponDefs[cur]->inventoryType != WEAPINVENTORY_ALTMODE)
				return cur;
			cur = bg_weaponDefs[cur]->altWeaponIndex;
		}
		return 0;
	}

	// @new
	bool InAltChain(unsigned int chainWeapon, unsigned int weaponIndex)
	{
		const unsigned int lastWeapon = *bg_numWeapons.get();
		unsigned int cur = chainWeapon;
		for (unsigned int steps = 0; cur && steps <= lastWeapon; ++steps)
		{
			if (cur == weaponIndex)
				return true;
			cur = bg_weaponDefs[cur]->altWeaponIndex;
			if (cur == chainWeapon)
				return false;
		}
		return false;
	}

	// @new — an altmode variant on its held base's ammo adds nothing to the cap: the base
	// already counts. A grenade launcher (own ammo) still counts.
	bool AltCountedThroughBase(const playerState_s* ps, unsigned int weaponIndex)
	{
		const WeaponDef* weapDef = bg_weaponDefs[weaponIndex];
		if (weapDef->inventoryType != WEAPINVENTORY_ALTMODE)
			return false;

		const unsigned int base = AltChainBase(weaponIndex);
		return base
			&& IsBitSet(ps->weapons, base)
			&& bg_weaponDefs[base]->iAmmoIndex == weapDef->iAmmoIndex;
	}

	// @new
	bool AltChainInHandOnly(unsigned int weaponIndex)
	{
		const unsigned int lastWeapon = *bg_numWeapons.get();
		unsigned int cur = weaponIndex;
		for (unsigned int steps = 0; cur && steps <= lastWeapon; ++steps)
		{
			if (T4M::WeaponDef_HasT4MFields(bg_weaponDefs[cur]) && bg_weaponDefs[cur]->altModeInHandOnly)
				return true;
			cur = bg_weaponDefs[cur]->altWeaponIndex;
			if (cur == weaponIndex)
				return false;
		}
		return false;
	}
}

namespace T4M
{
	// @modified — sub_41D800 (BG_GetAmmoPlayerMax). weaponIndexToSkip drops its whole alt
	// chain, and an altmode variant sharing its held base's ammo is skipped. DETOURED — do not call directly.
	extern "C" int __cdecl BG_GetAmmoPlayerMax(const playerState_s* ps, unsigned int weaponIndex, unsigned int weaponIndexToSkip)
	{
		const WeaponDef* weapDef = bg_weaponDefs[weaponIndex];
		if (weapDef->iSharedAmmoCapIndex >= 0)
			return bg_sharedAmmoCaps[weapDef->iSharedAmmoCapIndex]->iSharedAmmoCap;

		if (weapDef->bClipOnly)
			return T4::game::BG_GetClipSize(weapDef);

		int total = 0;
		const unsigned int lastWeapon = *bg_numWeapons.get();
		for (unsigned int thisWeapIdx = 0; thisWeapIdx <= lastWeapon; ++thisWeapIdx)
		{
			if (thisWeapIdx == weaponIndexToSkip || !IsBitSet(ps->weapons, thisWeapIdx))
				continue;

			const WeaponDef* thisWeapDef = bg_weaponDefs[thisWeapIdx];
			if (thisWeapDef->iAmmoIndex != weapDef->iAmmoIndex)
				continue;

			if (weaponIndexToSkip && InAltChain(weaponIndexToSkip, thisWeapIdx))
				continue;
			if (AltCountedThroughBase(ps, thisWeapIdx))
				continue;

			if (thisWeapDef->iSharedAmmoCapIndex >= 0)
				return bg_sharedAmmoCaps[thisWeapDef->iSharedAmmoCapIndex]->iSharedAmmoCap;

			total += thisWeapDef->iMaxAmmo;
		}
		return total;
	}

	// @wrapper — usercall(weaponIndex@eax ; ps, weaponIndexToSkip) -> eax ; caller cleans
	__declspec(naked) void BG_GetAmmoPlayerMax_Wrapper()
	{
		__asm
		{
			push [esp+8]            ; weaponIndexToSkip
			push eax                ; weaponIndex
			push [esp+0Ch]          ; ps
			call T4M::BG_GetAmmoPlayerMax
			add  esp, 0Ch
			retn
		}
	}

	// @modified — sub_41D6A0 (BG_TakePlayerWeapon). The alt-chain loop no longer zeroes an
	// ammo pool the taken weapon uses: what other weapons keep was set just above. DETOURED — do not call directly.
	extern "C" int __cdecl BG_TakePlayerWeapon(playerState_s* ps, unsigned int weaponIndex, int takeAwayAmmo)
	{
		if (!IsBitSet(ps->weapons, weaponIndex))
			return 0;

		const WeaponDef* weapDef = bg_weaponDefs[weaponIndex];
		ClearBit(ps->weapons, weaponIndex);

		if (takeAwayAmmo)
		{
			// AmmoAfterWeaponRemoved, inlined by vanilla
			const int maxAfterRemoval = T4::game::BG_GetAmmoPlayerMax(ps, weaponIndex, weaponIndex);
			int ammo = 0;
			if (maxAfterRemoval)
			{
				ammo = ps->ammo[bg_weaponDefs[weaponIndex]->iAmmoIndex];
				if (ammo > maxAfterRemoval)
					ammo = maxAfterRemoval;
			}
			ps->ammo[bg_weaponDefs[weaponIndex]->iAmmoIndex] = ammo;
			ps->ammoclip[bg_weaponDefs[weaponIndex]->iClipIndex] = 0;
		}

		for (unsigned int cur = weapDef->altWeaponIndex; cur; cur = bg_weaponDefs[cur]->altWeaponIndex)
		{
			if (!IsBitSet(ps->weapons, cur))
				break;

			if (takeAwayAmmo)
			{
				if (bg_weaponDefs[cur]->iAmmoIndex != weapDef->iAmmoIndex)
					ps->ammo[bg_weaponDefs[cur]->iAmmoIndex] = 0;
				ps->ammoclip[bg_weaponDefs[cur]->iClipIndex] = 0;
			}

			ClearBit(ps->weapons, cur);
		}

		// WaW-only: taking any weapon cancels a bipod deploy.
		if (ps->weaponstate == WEAPON_DEPLOYING || ps->weaponstate == WEAPON_DEPLOYED || ps->weaponstate == WEAPON_BREAKING_DOWN)
		{
			ps->eFlags &= ~0x300;
			ps->weapFlags &= ~2;
			ps->pm_flags = static_cast<decltype(ps->pm_flags)>(ps->pm_flags & ~0x200);
			ps->weaponTime = 0;
			ps->weaponDelay = 0;
			ps->weaponstate = WEAPON_READY;
			if (ps->pm_type < 8)
				ps->weapAnim = ~ps->weapAnim & 0x200;
		}

		if (weaponIndex == ps->weapon)
			ps->weapon = 0;

		return 1;
	}

	// @wrapper — usercall(weaponIndex@edi, ps@esi ; takeAwayAmmo) -> eax ; caller cleans
	__declspec(naked) void BG_TakePlayerWeapon_Wrapper()
	{
		__asm
		{
			push [esp+4]            ; takeAwayAmmo
			push edi                ; weaponIndex
			push esi                ; ps
			call T4M::BG_TakePlayerWeapon
			add  esp, 0Ch
			retn
		}
	}

	// @modified — sub_4FDC10 (TransferPlayerAmmoToWeaponEntity). An alt item on the first
	// item's ammo gets no reserve, and is left empty when it also shares the clip, so reserve
	// and clip travel once. Only caller: Drop_Weapon (sub_4FDF90). DETOURED — do not call directly.
	extern "C" int __cdecl TransferPlayerAmmoToWeaponEntity(gentity_s* player, gentity_s* weaponEnt, int transferWeapon)
	{
		int total = 0;
		for (int i = 0; i < 2; ++i)
		{
			if (transferWeapon <= 0)
				continue;

			const WeaponDef* weapDef = bg_weaponDefs[transferWeapon];
			const int clipIndex = weapDef->iClipIndex;

			// GetNonClipAmmoToTransferToWeaponEntity, inlined by vanilla
			int ammo = player->client->ps.ammo[weapDef->iAmmoIndex]
				- T4::game::BG_GetAmmoPlayerMax(&player->client->ps, transferWeapon, transferWeapon);
			if (ammo < 0)
				ammo = 0;

			item_ent_t* item = &weaponEnt->u.item[i];
			if (i)
			{
				const WeaponDef* firstDef = bg_weaponDefs[weaponEnt->u.item[0].index];
				if (firstDef->iAmmoIndex == weapDef->iAmmoIndex)
				{
					if (firstDef->iClipIndex == clipIndex)
					{
						item->index = 0;
						item->ammoCount = 0;
						item->clipAmmoCount = 0;
						transferWeapon = weapDef->altWeaponIndex;
						continue;
					}
					ammo = 0;
				}
			}

			item->index = transferWeapon;
			item->ammoCount = ammo;
			item->clipAmmoCount = player->client->ps.ammoclip[clipIndex];
			total += item->clipAmmoCount + item->ammoCount;
			transferWeapon = bg_weaponDefs[transferWeapon]->altWeaponIndex;
		}
		return total;
	}

	// @wrapper — usercall(transferWeapon@eax, weaponEnt@ecx ; player) -> eax ; caller cleans
	__declspec(naked) void TransferPlayerAmmoToWeaponEntity_Wrapper()
	{
		__asm
		{
			push eax                ; transferWeapon
			push ecx                ; weaponEnt
			push [esp+0Ch]          ; player
			call T4M::TransferPlayerAmmoToWeaponEntity
			add  esp, 0Ch
			retn
		}
	}

	// @modified — sub_469FF0 (WaW's NextWeapInCycle specialized to: forward, primaries that
	// have an alt). Skips altModeInHandOnly chains. Only caller: CG_AltWeaponToggleIndex
	// (sub_46A250), which feeds the d-pad slot test, its icon and the toggle key. DETOURED — do not call directly.
	extern "C" unsigned int __cdecl NextPrimaryWeapWithAlt(unsigned int startWeaponIndex, const playerState_s* ps, bool skipEmpties)
	{
		const unsigned int highestWeapIndex = *bg_numWeapons.get();
		if (!startWeaponIndex)
			startWeaponIndex = 1;

		unsigned int weaponIndex = startWeaponIndex;
		while (true)
		{
			weaponIndex = (weaponIndex + highestWeapIndex) % highestWeapIndex + 1;
			if (weaponIndex == startWeaponIndex)
				return 0;

			const WeaponDef* weapDef = bg_weaponDefs[weaponIndex];
			if (weapDef->inventoryType != WEAPINVENTORY_PRIMARY || !IsBitSet(ps->weapons, weaponIndex))
				continue;
			if (skipEmpties && !(ps->ammoclip[weapDef->iClipIndex] + ps->ammo[weapDef->iAmmoIndex]))
				continue;
			if (!weapDef->altWeaponIndex)
				continue;
			if (AltChainInHandOnly(weaponIndex))
				continue;

			return weaponIndex;
		}
	}

	// @wrapper — usercall(startWeaponIndex@eax ; ps, skipEmpties) -> eax ; caller cleans
	__declspec(naked) void NextPrimaryWeapWithAlt_Wrapper()
	{
		__asm
		{
			push [esp+8]            ; skipEmpties
			push [esp+8]            ; ps
			push eax                ; startWeaponIndex
			call T4M::NextPrimaryWeapWithAlt
			add  esp, 0Ch
			retn
		}
	}
}

// Init-time (Sys_RunInit): no engine prints here.
void PatchT4MAM_WeaponAltMode()
{
	Detours::X86::DetourFunction(T4M::GetAddress("BG_GetAmmoPlayerMax"), (uintptr_t)&T4M::BG_GetAmmoPlayerMax_Wrapper, Detours::X86Option::USE_JUMP);
	Detours::X86::DetourFunction(T4M::GetAddress("BG_TakePlayerWeapon"), (uintptr_t)&T4M::BG_TakePlayerWeapon_Wrapper, Detours::X86Option::USE_JUMP);
	Detours::X86::DetourFunction(T4M::GetAddress("TransferPlayerAmmoToWeaponEntity"), (uintptr_t)&T4M::TransferPlayerAmmoToWeaponEntity_Wrapper, Detours::X86Option::USE_JUMP);
	Detours::X86::DetourFunction(T4M::GetAddress("NextPrimaryWeapWithAlt"), (uintptr_t)&T4M::NextPrimaryWeapWithAlt_Wrapper, Detours::X86Option::USE_JUMP);
}
