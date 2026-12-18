// ==========================================================
// T4M project
//
// Component: clientdll
// Purpose: Wristwatch of the player's view model: bones j_watch_hour / j_watch_minute /
//          j_watch_second turned about their X axis after DObjCalcSkel.
//          Plan: plans/plan_viewmodel_watch.md
// ==========================================================

#include "StdInc.h"
#include "T4.h"
#include <cmath>
#include <cstring>

using namespace T4::engine;

namespace
{
	const char* const kHandBones[3] = { "j_watch_hour", "j_watch_minute", "j_watch_second" };

	struct WatchModel
	{
		const XModel* model;
		const char*   name;
		int           numBones;
		int           bone[3];   // model bone index, -1 if absent
		int           parent[3];
		float         offset[3][3];  // bind translation in the parent frame
	};

	constexpr int kCacheSlots = 32;
	SRWLOCK    g_lock = SRWLOCK_INIT;
	WatchModel g_cache[kCacheSlots];
	int        g_cacheNext;

	inline bool TestBit(const int* bits, int index)
	{
		return (bits[index >> 5] & (0x80000000u >> (index & 31))) != 0;
	}

	inline bool IsCurrent(const WatchModel& w, const XModel* model)
	{
		return w.model == model && w.name == model->name && w.numBones == (unsigned char)model->numBones;
	}

	// Caller holds g_lock.
	const WatchModel* Find(const XModel* model)
	{
		for (int i = 0; i < kCacheSlots; ++i)
			if (IsCurrent(g_cache[i], model))
				return &g_cache[i];
		return nullptr;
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

	inline bool UnitQuat(const float* q, float* o)
	{
		const float len = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
		if (len < 1e-6f)
			return false;
		for (int c = 0; c < 4; ++c)
			o[c] = q[c] / len;
		return true;
	}

	WatchModel Scan(const XModel* model)
	{
		WatchModel w = { model, model->name, (unsigned char)model->numBones, { -1, -1, -1 }, { -1, -1, -1 } };
		const int numRoot = (unsigned char)model->numRootBones;
		for (int i = 0; i < w.numBones && model->boneNames; ++i)
		{
			const char* name = SL_ConvertToString(model->boneNames[i], SCRIPTINSTANCE_SERVER);
			for (int k = 0; k < 3; ++k)
				if (name && !strcmp(name, kHandBones[k]) && i >= numRoot && model->parentList && model->baseMat)
					w.bone[k] = i;
		}
		// baseMat = bind pose in model space, computed before the loader zeroes model->trans of a
		// viewhands model (useBones byte 0, CoD4 XModelLoadParts): it still holds the hand offsets.
		for (int k = 0; k < 3; ++k)
		{
			const int b = w.bone[k];
			if (b < 0)
				continue;
			const int p = b - (unsigned char)model->parentList[b - numRoot];
			float pq[4];
			if (!UnitQuat(model->baseMat[p].quat, pq))
			{
				w.bone[k] = -1;
				continue;
			}
			const float d[3] = {
				model->baseMat[b].trans[0] - model->baseMat[p].trans[0],
				model->baseMat[b].trans[1] - model->baseMat[p].trans[1],
				model->baseMat[b].trans[2] - model->baseMat[p].trans[2] };
			const float inv[4] = { -pq[0], -pq[1], -pq[2], pq[3] };
			w.parent[k] = p;
			QuatRotate(inv, d, w.offset[k]);
		}
		return w;
	}

	void Lookup(const XModel* model, WatchModel* out)
	{
		AcquireSRWLockShared(&g_lock);
		const WatchModel* w = Find(model);
		if (w)
			*out = *w;
		ReleaseSRWLockShared(&g_lock);
		if (w)
			return;

		*out = Scan(model);
		AcquireSRWLockExclusive(&g_lock);
		if (!Find(model))
		{
			g_cache[g_cacheNext] = *out;
			g_cacheNext = (g_cacheNext + 1) % kCacheSlots;
		}
		ReleaseSRWLockExclusive(&g_lock);
	}

	// Seconds since midnight shown by the watch.
	double WatchSeconds()
	{
		const float clock = watch_clock ? watch_clock->current.value : -1.0f;
		double ms;
		if (clock < 0.0f)
		{
			SYSTEMTIME st;
			GetLocalTime(&st);
			ms = ((st.wHour * 60.0 + st.wMinute) * 60.0 + st.wSecond) * 1000.0 + st.wMilliseconds;
		}
		else
			ms = clock * 60000.0 + level->time;  // script gettime() (sub_516B80) = level.time
		double s = ms / 1000.0;
		const int beat = watch_beat ? watch_beat->current.integer : 5;
		if (beat > 0)
			s = floor(s * beat) / beat;
		s = fmod(s, 86400.0);
		return s < 0.0 ? s + 86400.0 : s;
	}

	void HandAngles(double s, double* deg)
	{
		deg[0] = fmod(s, 43200.0) / 120.0;
		deg[1] = fmod(s, 3600.0) / 10.0;
		deg[2] = fmod(s, 60.0) * 6.0;
	}

	// q = q * (rotation of -deg about local X): clockwise seen from outside the dial.
	void TurnAboutX(DObjAnimMat& m, double deg)
	{
		const double half = -deg * 0.00872664625997164788;
		const float rs = (float)sin(half), rc = (float)cos(half);
		const float x = m.quat[0], y = m.quat[1], z = m.quat[2], w = m.quat[3];
		m.quat[0] = w * rs + x * rc;
		m.quat[1] = y * rc + z * rs;
		m.quat[2] = z * rc - y * rs;
		m.quat[3] = w * rc - x * rs;
	}
}

namespace T4M
{
	// @new — under the DObj lock, after Sling_PostSkel (PatchT4MAM_DObjPose.cpp). `before` = skel bits
	// before the first DObjCalcSkel: a hand already turned this frame is not turned again.
	void Watch_PostSkel(DObj_s* obj, const cpose_t* pose, const int* before)
	{
		if (!pose || pose != &cgArray->viewModelPose || !obj->models)
			return;

		int skelBits[8];
		T4M::DObjSkelBits(obj, skelBits);
		int newBits[8];
		int any = 0;
		for (int i = 0; i < 8; ++i)
		{
			newBits[i] = skelBits[i] & ~before[i];
			any |= newBits[i];
		}
		if (!any)
			return;

		double deg[3];
		bool timed = false;
		int boneOffset = 0;
		for (int m = 0; m < obj->numModels; ++m)
		{
			const XModel* model = obj->models[m];
			if (!model)
				break;
			WatchModel w;
			Lookup(model, &w);
			for (int k = 0; k < 3; ++k)
			{
				if (w.bone[k] < 0 || !TestBit(newBits, boneOffset + w.bone[k]) || !TestBit(skelBits, boneOffset + w.parent[k]))
					continue;
				if (!timed)
				{
					HandAngles(WatchSeconds(), deg);
					timed = true;
				}
				// No anim carries the hands: on a viewhands model they sit on the parent's origin.
				const DObjAnimMat& parent = obj->skel.mat[boneOffset + w.parent[k]];
				DObjAnimMat& m = obj->skel.mat[boneOffset + w.bone[k]];
				float pq[4], t[3];
				if (!UnitQuat(parent.quat, pq))
					continue;
				QuatRotate(pq, w.offset[k], t);
				m.trans[0] = parent.trans[0] + t[0];
				m.trans[1] = parent.trans[1] + t[1];
				m.trans[2] = parent.trans[2] + t[2];
				TurnAboutX(m, deg[k]);
			}
			boneOffset += (unsigned char)model->numBones;
		}
	}

	// @new — `watch_info`
	void Watch_Info_f()
	{
		const double s = WatchSeconds();
		const int whole = (int)s;
		Com_Printf(0, "[T4M] watch %02d:%02d:%04.1f, watch_clock %.3f (%s), watch_beat %d, level.time %d\n",
			whole / 3600, whole / 60 % 60, fmod(s, 60.0), watch_clock ? watch_clock->current.value : -1.0f,
			watch_clock && watch_clock->current.value >= 0.0f ? "level" : "PC clock",
			watch_beat ? watch_beat->current.integer : 5, (int)level->time);

		AcquireSRWLockShared(&g_lock);
		for (int i = 0; i < kCacheSlots; ++i)
		{
			const WatchModel& w = g_cache[i];
			if (!w.model || (w.bone[0] < 0 && w.bone[1] < 0 && w.bone[2] < 0))
				continue;
			Com_Printf(0, "  %s (%d bones):\n", w.name, w.numBones);
			for (int k = 0; k < 3; ++k)
				if (w.bone[k] >= 0)
					Com_Printf(0, "    %s %d, parent %d, offset %.4f %.4f %.4f\n", kHandBones[k], w.bone[k], w.parent[k],
						w.offset[k][0], w.offset[k][1], w.offset[k][2]);
		}
		ReleaseSRWLockShared(&g_lock);
	}
}
