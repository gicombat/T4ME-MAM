// ==========================================================
// T4M project
//
// Component: clientdll
// Purpose: cg_thirdPerson 3. Shoulder camera on the predicted eye; the usercmd gun angles, which the SP server
//          fires along (sub_551380), aim from the eye at the point under the crosshair; crosshair drawn at the
//          centre; scoped weapons aim in first person. Plan: plans/plan_thirdperson_mode3.md
// ==========================================================

#include "StdInc.h"
#include "T4.h"
#include "MemoryMgr.h"
#include <cmath>
#include <cstring>
#include <safetyhook.hpp>

using namespace T4::engine;

namespace
{
	constexpr int   kMode               = 3;
	constexpr int   kVanillaCameraFlags = 0x4300;    // ps.eFlags: turret 0x300, vehicle 0x4000
	constexpr int   kForcedThirdPerson  = 0x10000;   // eFlag that forces third person in sub_461220
	constexpr int   kPmDead             = 8;         // sub_45ED20: pm_type >= 8 uses the death yaw
	constexpr int   kCameraMask         = 0x811;     // sub_45ED20 -> sub_42F220
	constexpr int   kShotMask           = 0x280E833; // client bullet trace sub_467B60
	constexpr float kShotRange          = 8192.0f;
	constexpr float kStillSpeed         = 10.0f;
	constexpr float kSwapMs             = 150.0f;
	constexpr int   kSnapMs             = 1000;
	const float kCamMins[3] = { -4.0f, -4.0f, -4.0f };  // unk_84BDB0
	const float kCamMaxs[3] = { 4.0f, 4.0f, 4.0f };     // unk_84BDBC
	const float kNoBox[3] = {};

	float g_shoulder = 1.0f;  // +1 right shoulder, -1 left
	float g_shoulderBlend = 1.0f;
	bool  g_sprintWasDown;
	int   g_shoulderTime = -1;

	inline float Dot3(const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

	void AngleVectors(const float* angles, float* forward, float* right, float* up)
	{
		const float d = 0.0174532925f;
		const float sp = sinf(angles[0] * d), cp = cosf(angles[0] * d);
		const float sy = sinf(angles[1] * d), cy = cosf(angles[1] * d);
		const float sr = sinf(angles[2] * d), cr = cosf(angles[2] * d);
		forward[0] = cp * cy;
		forward[1] = cp * sy;
		forward[2] = -sp;
		right[0] = -sr * sp * cy + cr * sy;
		right[1] = -sr * sp * sy - cr * cy;
		right[2] = -sr * cp;
		up[0] = cr * sp * cy + sr * sy;
		up[1] = cr * sp * sy - sr * cy;
		up[2] = cr * cp;
	}

	bool Mode3(const cg_s* cg)
	{
		const dvar_t* tp = *cg_thirdPerson;
		const playerState_s& ps = cg->predictedPlayerState;
		return tp && tp->current.integer == kMode && !(ps.eFlags & kVanillaCameraFlags) && static_cast<int>(ps.pm_type) < kPmDead;
	}

	bool ScopedAds(const playerState_s& ps)
	{
		if (ps.fWeaponPosFrac <= 0.0f)
			return false;
		// BG_GetViewmodelWeaponIndex, sub_41D570
		const unsigned int weapon = (ps.weapFlags & 2) ? static_cast<unsigned int>(ps.offHandIndex) : ps.weapon;
		const WeaponDef* def = weapon ? bg_weaponDefs[weapon] : nullptr;
		return def && def->overlayMaterial;
	}

	// Sprint pressed while aiming and standing still swaps the shoulder; the camera slides over kSwapMs.
	void UpdateShoulder(const cg_s* cg, const playerState_s& ps)
	{
		if (cg->time == g_shoulderTime)
			return;
		const bool down = kb_sprint->active != 0;
		const float speedSq = ps.velocity[0] * ps.velocity[0] + ps.velocity[1] * ps.velocity[1];
		if (down && !g_sprintWasDown && ps.fWeaponPosFrac > 0.0f && speedSq < kStillSpeed * kStillSpeed)
			g_shoulder = -g_shoulder;
		g_sprintWasDown = down;

		// cg.time goes back on a savegame load: snap instead of sliding.
		const int dt = cg->time - g_shoulderTime;
		g_shoulderTime = cg->time;
		if (dt <= 0 || dt > kSnapMs)
			g_shoulderBlend = g_shoulder;
		else if (g_shoulderBlend < g_shoulder)
			g_shoulderBlend = fminf(g_shoulder, g_shoulderBlend + 2.0f * dt / kSwapMs);
		else
			g_shoulderBlend = fmaxf(g_shoulder, g_shoulderBlend - 2.0f * dt / kSwapMs);
		g_shoulderBlend = fmaxf(-1.0f, fminf(1.0f, g_shoulderBlend));
	}

	void CameraSweep(int skip, const float* from, const float* to, float* out)
	{
		trace_t tr = {};
		T4::game::CG_Trace(&tr, from, kCamMins, kCamMaxs, to, skip, kCameraMask, 0, 0, 0);
		for (int i = 0; i < 3; ++i)
			out[i] = from[i] + (to[i] - from[i]) * tr.fraction;
	}

	// @new — mode 3 view. The camera looks along the view angles from behind the shoulder; the shot goes from the
	// eye to what the centre of the screen shows.
	void Mode3View(cg_s* cg)
	{
		const playerState_s& ps = cg->predictedPlayerState;
		const int skip = ps.clientNum;
		float eye[3];
		T4::game::CG_GetPlayerViewOrigin(cg->localClientNum, &ps, eye);
		UpdateShoulder(cg, ps);

		float forward[3], right[3], up[3];
		AngleVectors(cg->refdefViewAngles, forward, right, up);
		const float side = (cg_thirdPersonShoulderSide ? cg_thirdPersonShoulderSide->current.value : 18.0f) * g_shoulderBlend;
		const float height = cg_thirdPersonShoulderUp ? cg_thirdPersonShoulderUp->current.value : 6.0f;
		const float range = cg_thirdPersonShoulderRange ? cg_thirdPersonShoulderRange->current.value : 60.0f;

		float shoulder[3], back[3], cam[3];
		for (int i = 0; i < 3; ++i)
			shoulder[i] = eye[i] + right[i] * side + up[i] * height;
		CameraSweep(skip, eye, shoulder, shoulder);
		for (int i = 0; i < 3; ++i)
			back[i] = shoulder[i] - forward[i] * range;
		CameraSweep(skip, shoulder, back, cam);

		refdef_s& rd = cg->refdef;
		for (int i = 0; i < 3; ++i)
		{
			rd.vieworg[i] = cam[i];
			rd.viewaxis[0][i] = forward[i];
			rd.viewaxis[1][i] = -right[i];
			rd.viewaxis[2][i] = up[i];
		}

		// Nothing behind the eye counts: the ray starts at the eye's depth.
		float toEye[3] = { eye[0] - cam[0], eye[1] - cam[1], eye[2] - cam[2] };
		const float depth = fmaxf(0.0f, Dot3(toEye, forward));
		float start[3], end[3], dir[3];
		for (int i = 0; i < 3; ++i)
		{
			start[i] = cam[i] + forward[i] * depth;
			end[i] = cam[i] + forward[i] * kShotRange;
		}
		trace_t tr = {};
		T4::game::CG_Trace(&tr, start, kNoBox, kNoBox, end, skip, kShotMask, 1, 1, 1);
		for (int i = 0; i < 3; ++i)
			dir[i] = start[i] + (end[i] - start[i]) * tr.fraction - eye[i];
		if (Dot3(dir, forward) < 1.0f)
			memcpy(dir, forward, sizeof(dir));

		const float rad2deg = 57.2957795f;
		cg->gunPitch = -atan2f(dir[2], sqrtf(dir[0] * dir[0] + dir[1] * dir[1])) * rad2deg;
		cg->gunYaw = atan2f(dir[1], dir[0]) * rad2deg;
		cg->gunXOfs = 0.0f;
		cg->gunYOfs = 0.0f;
		cg->gunZOfs = 0.0f;
	}
}

// Read by the naked crosshair wrapper: file scope for the inline assembler.
static bool      s_active;  // mode 3 drew this frame's view; cleared by CG_UpdateThirdPerson, which runs first
static uintptr_t s_offsetThirdPersonView;
static uintptr_t s_updateThirdPerson;
static uintptr_t s_drawBulletImpacts;
static uintptr_t s_calcCrosshairPosition;
static uintptr_t s_drawCrosshair;

namespace
{
	// @modified — sub_45ED20 CG_OffsetThirdPersonView: mode 3, else vanilla.
	void __cdecl CG_OffsetThirdPersonView_Hook(cg_s* cg)
	{
		if (Mode3(cg))
		{
			Mode3View(cg);
			s_active = true;
			return;
		}
		reinterpret_cast<void(__cdecl*)(cg_s*)>(s_offsetThirdPersonView)(cg);
	}

	// @modified — sub_461220: vanilla, then first person while a scoped weapon aims in mode 3.
	void __cdecl CG_UpdateThirdPerson_Hook()
	{
		s_active = false;
		reinterpret_cast<void(__cdecl*)()>(s_updateThirdPerson)();
		cg_s* cg = cgArray;
		const playerState_s& ps = cg->predictedPlayerState;
		if (cg->renderingThirdPerson && Mode3(cg) && !(ps.eFlags & kForcedThirdPerson) && ScopedAds(ps))
			cg->renderingThirdPerson = 0;
	}

	// @modified — sub_468D30 CG_DrawBulletImpacts: in third person the local player's impacts follow
	// clientInfo.playerAngles; in mode 3 they follow the gun angles sent to the server.
	void __cdecl CG_DrawBulletImpacts_Hook(int localClientNum, centity_s* cent, int a2, int a3, int a4, int a5, int a6)
	{
		using Fn = void(__cdecl*)(int, centity_s*, int, int, int, int, int);
		cg_s* cg = cgArray;
		float* angles = nullptr;
		float saved[3];
		const int number = cent ? cent->nextState.number : -1;
		if (s_active && cg->nextSnap && number == cg->nextSnap->ps.clientNum && number >= 0 && number < 4)
		{
			angles = cg->bgs.clientInfo[number].playerAngles;
			memcpy(saved, angles, sizeof(saved));
			angles[0] = cg->gunPitch;
			angles[1] = cg->gunYaw;
		}
		reinterpret_cast<Fn>(s_drawBulletImpacts)(localClientNum, cent, a2, a3, a4, a5, a6);
		if (angles)
			memcpy(angles, saved, sizeof(saved));
	}

	// @modified — sub_43E0D0 CG_DrawCrosshair returns at once in third person; mode 3 draws it, at full ADS too
	// (cg_drawGun hides it there only because the viewmodel shows the sights).
	void __cdecl CG_DrawCrosshair_Hook(int localClientNum)
	{
		using Fn = void(__cdecl*)(int);
		if (!s_active)
		{
			reinterpret_cast<Fn>(s_drawCrosshair)(localClientNum);
			return;
		}
		cg_s* cg = cgArray;
		dvar_t* drawGun = *cg_drawGun;
		const int savedThirdPerson = cg->renderingThirdPerson;
		const bool savedDrawGun = drawGun ? drawGun->current.enabled : false;
		cg->renderingThirdPerson = 0;
		if (drawGun)
			drawGun->current.enabled = false;
		reinterpret_cast<Fn>(s_drawCrosshair)(localClientNum);
		cg->renderingThirdPerson = savedThirdPerson;
		if (drawGun)
			drawGun->current.enabled = savedDrawGun;
	}
}

// @wrapper — usercall(cg@edx, x@edi, y@esi). Mode 3: the centre of the screen is the shot target.
__declspec(naked) void W_CG_CalcCrosshairPosition()
{
	__asm
	{
		cmp  byte ptr [s_active], 0
		je   vanilla
		mov  dword ptr [edi], 0
		mov  dword ptr [esi], 0
		ret
	vanilla:
		jmp  dword ptr [s_calcCrosshairPosition]
	}
}

void PatchT4MAM_ThirdPerson()
{
	// Dvar_RegisterInt of cg_thirdPerson in sub_65ED80: max `push 2` -> 3.
	const uintptr_t maxSite = T4M::GetAddress("cg_thirdPerson_max_site");
	if (*reinterpret_cast<const unsigned short*>(maxSite) == 0x026A)
		Memory::VP::Patch<unsigned char>(maxSite + 1, kMode);

	static auto view = safetyhook::create_inline(T4M::GetAddress("CG_OffsetThirdPersonView"), &CG_OffsetThirdPersonView_Hook);
	static auto update = safetyhook::create_inline(T4M::GetAddress("CG_UpdateThirdPerson"), &CG_UpdateThirdPerson_Hook);
	static auto impacts = safetyhook::create_inline(T4M::GetAddress("CG_DrawBulletImpacts"), &CG_DrawBulletImpacts_Hook);
	static auto crosshairPos = safetyhook::create_inline(T4M::GetAddress("CG_CalcCrosshairPosition"), &W_CG_CalcCrosshairPosition);
	static auto crosshair = safetyhook::create_inline(T4M::GetAddress("CG_DrawCrosshair"), &CG_DrawCrosshair_Hook);
	s_offsetThirdPersonView = view.trampoline().address();
	s_updateThirdPerson = update.trampoline().address();
	s_drawBulletImpacts = impacts.trampoline().address();
	s_calcCrosshairPosition = crosshairPos.trampoline().address();
	s_drawCrosshair = crosshair.trampoline().address();
}
