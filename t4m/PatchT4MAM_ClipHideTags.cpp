// View model tags driven by clip ammo (plans/plan_weapon_clip_hide_tags.md):
// - clipHideTag<1..12> (tag) / clipHideTag<1..12>Ammo: hidden while the clip holds that many rounds or fewer;
// - clipHideTag<1..12>Follow: degrees clipFollowTag turns about its clipFollowAxis while that tag is hidden.
// During a reload the shown ammo is the clip until the anim's show_full_magazine note (Vanguard), the clip after
// the reload from it (from the start without the note); the follower is only turned when the note falls inside
// the anim (magazine swapped off screen), else the reload anim poses it.
// - clipHideEffect on clipHideEffectTag / clipHideSound: when a shot takes the clip down to a tag's ammo.
// - clipSpinTag turns about its clipSpinAxis by clipSpinOffset + clipSpinDegrees * rounds fired / clip size
//   (shown ammo, as above: a pan magazine).
#include "StdInc.h"
#include "t4_headers.h"
#include "T4.h"
#include <safetyhook.hpp>
#include <cmath>

using namespace T4::engine;
using namespace T4::game;

namespace
{
	unsigned int ViewWeaponIndex(const playerState_s* ps)
	{
		return (ps->weapFlags & 2) ? ps->offHandIndex : ps->weapon;
	}

	// nullptr without T4M fields (no weapon in hand: "none").
	const WeaponDef* ViewWeaponDef(const playerState_s* ps)
	{
		const WeaponDef* weapDef = bg_weaponDefs[ViewWeaponIndex(ps)];
		return T4M::WeaponDef_HasT4MFields(weapDef) ? weapDef : nullptr;
	}

	bool Reloading(const playerState_s* ps)
	{
		return ps->weaponstate >= WEAPON_RELOADING && ps->weaponstate <= WEAPON_RELOAD_END;
	}

	bool Authored(const char* s)
	{
		return s && *s;
	}

	struct Shown
	{
		int ammo;       // rounds the view model shows
		bool follow;    // clipFollowTag turned by T4M
	};

	// Time (0..1) of the show_full_magazine note of the reload anim in progress, 0 without it.
	float ShowFullTime(const playerState_s* ps, const WeaponDef* weapDef, const DObj_s* obj)
	{
		if (!obj || !obj->tree || !obj->tree->anims)
			return 0.0f;
		const WeaponAnimVariant* v = T4M::AnimVariant_ActiveReload(ps, weapDef);
		const int code = ps->weapAnim & ~0x200;
		const int slot = v ? T4M::VM_SLOT_VARIANT_BASE + (int)(v - weapDef->animVariants) : code == 0x0E ? 0xA : 9;
		const XAnim_s* anims = obj->tree->anims;
		if ((unsigned int)slot >= anims->size)
			return 0.0f;
		const XAnimParts* parts = reinterpret_cast<const XAnimParent_u*>(&anims->entries[slot].animParent)->parts;
		const unsigned int name = SL_FindLowercaseString("show_full_magazine", SCRIPTINSTANCE_SERVER);
		if (!parts || !parts->notify || !name)
			return 0.0f;
		for (int i = 0; i < (unsigned char)parts->notifyCount; ++i)
			if (parts->notify[i].name == name)
				return parts->notify[i].time;
		return 0.0f;
	}

	// Elapsed part (0..1) of the reload state, from the length pmove gave it.
	float ReloadProgress(const playerState_s* ps, const WeaponDef* weapDef)
	{
		const WeaponAnimVariant* v = T4M::AnimVariant_ActiveReload(ps, weapDef);
		const int code = ps->weapAnim & ~0x200;
		const int total = v && v->time ? v->time : code == 0x0E ? weapDef->iReloadEmptyTime : weapDef->iReloadTime;
		return total > 0 ? 1.0f - (float)ps->weaponTime / (float)total : 1.0f;
	}

	Shown ShownState(const playerState_s* ps, const WeaponDef* weapDef, const DObj_s* obj)
	{
		const int clip = ps->ammoclip[weapDef->iClipIndex];
		if (!Reloading(ps))
			return { clip, true };
		const float note = ShowFullTime(ps, weapDef, obj);
		if (ReloadProgress(ps, weapDef) < note)
			return { clip, true };
		return { clip + T4M::Reload_PendingAmmoAdd(ps), note > 0.0f };
	}

	bool TagHidden(const Shown& shown, const WeaponClipHideTag& t)
	{
		return Authored(t.tag) && shown.ammo <= t.ammo;
	}

	bool BoneIndex(const DObj_s* obj, const char* tag, unsigned char* bone)
	{
		const unsigned int name = SL_FindLowercaseString(tag, SCRIPTINSTANCE_SERVER);
		*bone = 0xFE;
		return name && DObjGetBoneIndex(obj, name, bone);
	}

	inline bool TestBit(const int* bits, int index)
	{
		return (bits[index >> 5] & (0x80000000u >> (index & 31))) != 0;
	}

	inline void QuatMul(const float* a, const float* b, float* o)
	{
		o[0] = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
		o[1] = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
		o[2] = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
		o[3] = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
	}

	inline void QuatRotate(const float* q, const float* v, float* o)
	{
		const float t[3] = {
			2.0f * (q[1] * v[2] - q[2] * v[1]),
			2.0f * (q[2] * v[0] - q[0] * v[2]),
			2.0f * (q[0] * v[1] - q[1] * v[0]) };
		o[0] = v[0] + q[3] * t[0] + (q[1] * t[2] - q[2] * t[1]);
		o[1] = v[1] + q[3] * t[1] + (q[2] * t[0] - q[0] * t[2]);
		o[2] = v[2] + q[3] * t[2] + (q[0] * t[1] - q[1] * t[0]);
	}

	// True if DObj bone `b` lies under `ancestor` in the same model (model bone `first` = DObj bone `base`).
	bool Under(const XModel* model, int base, int ancestor, int b)
	{
		const int numRoot = (unsigned char)model->numRootBones;
		int local = b - base;
		while (local >= numRoot)
		{
			local -= (unsigned char)model->parentList[local - numRoot];
			if (local + base == ancestor)
				return true;
		}
		return false;
	}

	// DObj bone `tag` and the bones under it turn `deg` about its local axis ("x" / "y" / "z", x if unset), unless
	// an earlier DObjCalcSkel of the frame already posed it (`before`).
	void TurnTag(DObj_s* obj, const int* before, unsigned char tag, const char* axisField, float deg)
	{
		int skelBits[8];
		T4M::DObjSkelBits(obj, skelBits);
		if (!TestBit(skelBits, tag) || TestBit(before, tag))
			return;

		// Model holding the tag.
		int base = 0, m = 0;
		for (; m < obj->numModels && obj->models[m]; ++m)
		{
			const int n = (unsigned char)obj->models[m]->numBones;
			if (tag < base + n)
				break;
			base += n;
		}
		if (m >= obj->numModels || !obj->models[m])
			return;
		const XModel* model = obj->models[m];
		const int end = base + (unsigned char)model->numBones;

		DObjAnimMat& pivot = obj->skel.mat[tag];
		const float len = sqrtf(pivot.quat[0] * pivot.quat[0] + pivot.quat[1] * pivot.quat[1] + pivot.quat[2] * pivot.quat[2] + pivot.quat[3] * pivot.quat[3]);
		if (len < 1e-6f)
			return;

		const char axisName = Authored(axisField) ? axisField[0] : 'x';
		const int axis = axisName == 'y' || axisName == 'Y' ? 1 : axisName == 'z' || axisName == 'Z' ? 2 : 0;
		const float half = deg * 0.00872664626f;
		float local[4] = { 0.0f, 0.0f, 0.0f, cosf(half) };
		local[axis] = sinf(half);

		// World rotation of the turn: q * local * q^-1 (q normalised), for the bones under the tag.
		const float q[4] = { pivot.quat[0] / len, pivot.quat[1] / len, pivot.quat[2] / len, pivot.quat[3] / len };
		const float qi[4] = { -q[0], -q[1], -q[2], q[3] };
		float tmp[4], world[4];
		QuatMul(q, local, tmp);
		QuatMul(tmp, qi, world);

		for (int b = tag + 1; b < end; ++b)
		{
			if (!TestBit(skelBits, b) || TestBit(before, b) || !Under(model, base, tag, b))
				continue;
			DObjAnimMat& c = obj->skel.mat[b];
			const float d[3] = { c.trans[0] - pivot.trans[0], c.trans[1] - pivot.trans[1], c.trans[2] - pivot.trans[2] };
			float r[3];
			QuatRotate(world, d, r);
			c.trans[0] = pivot.trans[0] + r[0];
			c.trans[1] = pivot.trans[1] + r[1];
			c.trans[2] = pivot.trans[2] + r[2];
			const float cq[4] = { c.quat[0], c.quat[1], c.quat[2], c.quat[3] };
			QuatMul(world, cq, c.quat);
		}

		const float pq[4] = { pivot.quat[0], pivot.quat[1], pivot.quat[2], pivot.quat[3] };
		QuatMul(pq, local, pivot.quat);
	}
}

namespace T4M
{
	// @new — every frame from T4M_ChooserHook_LowReady, once the view model DObj is set up for the frame.
	extern "C" void __cdecl ClipHideTags_Apply(const playerState_s* ps, weaponInfo_s* weapInfo)
	{
		DObj_s* obj = weapInfo->viewModelDObj;
		if (!obj)
			return;

		const WeaponDef* weapDef = ViewWeaponDef(ps);
		if (!weapDef)
			return;
		bool any = false;
		for (int k = 0; k < WEAPON_CLIP_HIDE_TAG_COUNT && !any; ++k)
			any = Authored(weapDef->clipHideTags[k].tag);
		if (!any)
			return;

		const Shown shown = ShownState(ps, weapDef, obj);
		for (int k = 0; k < WEAPON_CLIP_HIDE_TAG_COUNT; ++k)
		{
			const WeaponClipHideTag& t = weapDef->clipHideTags[k];
			unsigned char bone;
			if (!Authored(t.tag) || !BoneIndex(obj, t.tag, &bone))
				continue;

			unsigned int* word = bone < 128 ? &obj->hidePartBits[bone >> 5] : &DObjExtOf(obj)->hide[(bone >> 5) - 4];
			const unsigned int bit = 0x80000000u >> (bone & 31);
			if (TagHidden(shown, t))
				*word |= bit;
			else if (bone >= 128 || !(weapInfo->partBits[bone >> 5] & bit))   // keep the weapon's hideTags
				*word &= ~bit;
		}
	}

	// @new — under the DObj lock, after Watch_PostSkel (PatchT4MAM_DObjPose.cpp): clipFollowTag and the bones
	// under it turn about its local clipFollowAxis by the follow angles of the hidden tags. `before` = skel
	// bits before the first DObjCalcSkel: a bone already turned this frame is not turned again.
	void ClipFollow_PostSkel(DObj_s* obj, const cpose_t* pose, const int* before)
	{
		if (!pose || pose != &cgArray->viewModelPose || !obj->models)
			return;

		const playerState_s* ps = &cgArray->predictedPlayerState;
		const WeaponDef* weapDef = ViewWeaponDef(ps);
		if (!weapDef || !Authored(weapDef->clipFollowTag))
			return;

		const Shown shown = ShownState(ps, weapDef, obj);
		if (!shown.follow)
			return;
		float deg = 0.0f;
		for (int k = 0; k < WEAPON_CLIP_HIDE_TAG_COUNT; ++k)
			if (TagHidden(shown, weapDef->clipHideTags[k]))
				deg += weapDef->clipHideTags[k].follow;
		if (deg == 0.0f)
			return;

		unsigned char tag;
		if (BoneIndex(obj, weapDef->clipFollowTag, &tag))
			TurnTag(obj, before, tag, weapDef->clipFollowAxis, deg);
	}

	// @new — under the DObj lock, after ClipFollow_PostSkel (PatchT4MAM_DObjPose.cpp): clipSpinTag turns by
	// clipSpinOffset + clipSpinDegrees * rounds fired / clip size, from the shown ammo (reloads included).
	void ClipSpin_PostSkel(DObj_s* obj, const cpose_t* pose, const int* before)
	{
		if (!pose || pose != &cgArray->viewModelPose || !obj->models)
			return;

		const playerState_s* ps = &cgArray->predictedPlayerState;
		const WeaponDef* weapDef = ViewWeaponDef(ps);
		if (!weapDef || !Authored(weapDef->clipSpinTag) || weapDef->iClipSize <= 0)
			return;

		const int size = weapDef->iClipSize;
		const int ammo = ShownState(ps, weapDef, obj).ammo;
		const int fired = size - (ammo < 0 ? 0 : ammo > size ? size : ammo);
		const float deg = weapDef->clipSpinOffset + weapDef->clipSpinDegrees * (float)fired / (float)size;
		if (deg == 0.0f)
			return;

		unsigned char tag;
		if (BoneIndex(obj, weapDef->clipSpinTag, &tag))
			TurnTag(obj, before, tag, weapDef->clipSpinAxis, deg);
	}

	// @new — from the midhook at the entry of sub_46A5B0 (brass of a shot), where the vanilla view brass is bolted
	// to the view model: the local player's shot that leaves the clip at a tag's ammo plays clipHideEffect on
	// clipHideEffectTag and clipHideSound. Bolt-action weapons reach sub_46A5B0 on rechamber only.
	extern "C" void __cdecl ClipHide_OnEjectBrass(int localClientNum, const entityState_s* ent, unsigned int weapon)
	{
		const playerState_s* ps = &cgArray->predictedPlayerState;
		if (!ent || ent->number != ps->clientNum || weapon != ViewWeaponIndex(ps))
			return;
		const WeaponDef* weapDef = ViewWeaponDef(ps);
		if (!weapDef || (!weapDef->clipHideEffect && !weapDef->clipHideSound))
			return;

		const int clip = ps->ammoclip[weapDef->iClipIndex];
		bool crossed = false;
		for (int k = 0; k < WEAPON_CLIP_HIDE_TAG_COUNT && !crossed; ++k)
			crossed = Authored(weapDef->clipHideTags[k].tag) && clip == weapDef->clipHideTags[k].ammo;
		const bool debug = clipHide_debug && clipHide_debug->current.enabled;
		if (debug)
			Com_Printf(0, "[T4M][clipHide] %s shot, clip %d%s\n", weapDef->szInternalName, clip, crossed ? ": a tag hides" : "");
		if (!crossed)
			return;

		// clipHide_debugTest: the weapon's own muzzle flash and pickup sound instead, to tell the call from the assets.
		const bool test = debug && clipHide_debugTest && clipHide_debugTest->current.enabled;
		snd_alias_list_t* soundAlias = test ? weapDef->pickupSoundPlayer : weapDef->clipHideSound;
		FxEffectDef* effect = test ? weapDef->viewFlashEffect : weapDef->clipHideEffect;
		const int sound = soundAlias ? CG_PlayEntitySoundAlias(localClientNum, ent->number, soundAlias) : -1;
		const DObj_s* obj = cg_weaponsArray[weapon].viewModelDObj;
		unsigned char bone = 0xFE;
		const bool tagFound = obj && Authored(weapDef->clipHideEffectTag) && BoneIndex(obj, weapDef->clipHideEffectTag, &bone);
		if (effect && tagFound)
			CG_PlayBoltedEffect(localClientNum, effect, CG_VIEW_WEAPON_DOBJ_BASE + (int)weapon,
				SL_FindLowercaseString(weapDef->clipHideEffectTag, SCRIPTINSTANCE_SERVER));
		if (debug)
			Com_Printf(0, "[T4M][clipHide]   played%s: sound %s handle %d, effect %s on DObj %d bone %d\n", test ? " (test)" : "",
				soundAlias ? soundAlias->aliasName : "(none)", sound, effect ? effect->name : "(none)",
				effect && tagFound ? CG_VIEW_WEAPON_DOBJ_BASE + (int)weapon : -1, bone);
	}
}

void PatchT4MAM_ClipHideTags()
{
	static auto ejectBrassHook = safetyhook::create_mid(T4M::GetAddress("CG_EjectWeaponBrass"), [](SafetyHookContext& ctx)
	{
		T4M::ClipHide_OnEjectBrass(*reinterpret_cast<int*>(ctx.esp + 4), *reinterpret_cast<const entityState_s**>(ctx.esp + 8),
			static_cast<unsigned int>(ctx.eax));
	});
}
