// ==========================================================
// T4M project
//
// Component: xanim / dobj
// Purpose: Bones per DObj 128 -> 200 (assemblies; one xmodel stays <= 127).
//          Bone masks become 256 bits: words 0-3 in DObj_s, words 4-7 in DObjExt.
//          A DObj of 128 bones or less runs exactly like vanilla.
//          Plan: plans/plan_bone_limit_assembly_increase.md, RE: analysis/bone_limit_128_RE.md
// ==========================================================

#include "StdInc.h"
#include "T4.h"
#include "Hooking.h"
#include "MemoryMgr.h"
#include <cstring>
#include <cstddef>
#include <intrin.h>
#include <safetyhook.hpp>

using namespace T4::engine;

// Layouts this file reads, checked against the asm. The ASSERT_STRUCT_* of cod/ are inert in C++.
static_assert(sizeof(DObj_s) == 0x68 && offsetof(DObj_s, duplicateParts) == 0x4 && offsetof(DObj_s, numModels) == 0x9
	&& offsetof(DObj_s, numBones) == 0xA && offsetof(DObj_s, ignoreCollision) == 0xC && offsetof(DObj_s, skel) == 0x14
	&& offsetof(DObj_s, hidePartBits) == 0x50 && offsetof(DObj_s, models) == 0x64, "DObj_s");
static_assert(sizeof(DSkel) == 0x38 && offsetof(DSkel, timeStamp) == 0x30 && offsetof(DSkel, mat) == 0x34, "DSkel");
static_assert(sizeof(DObjAnimMat) == 0x20 && offsetof(DObjAnimMat, transWeight) == 0x1C, "DObjAnimMat");
static_assert(sizeof(DObjSkelMat) == 0x40, "DObjSkelMat");
static_assert(sizeof(DObjArchive_s) == 0x64 && offsetof(DObjArchive_s, hidePartBits) == 0x54, "DObjArchive_s");
static_assert(sizeof(DObjModel_s) == 0x8, "DObjModel_s");
static_assert(offsetof(XModel, numBones) == 0x4 && offsetof(XModel, numRootBones) == 0x5 && offsetof(XModel, boneNames) == 0x8
	&& offsetof(XModel, parentList) == 0xC && offsetof(XModel, quats) == 0x10 && offsetof(XModel, partClassification) == 0x18
	&& offsetof(XModel, baseMat) == 0x1C && offsetof(XModel, surfs) == 0x20 && offsetof(XModel, lodInfo) == 0x28
	&& offsetof(XModel, collSurfs) == 0x98 && offsetof(XModel, numCollSurfs) == 0x9C && offsetof(XModel, boneInfo) == 0xA4
	&& offsetof(XModel, collLod) == 0xC6, "XModel");
static_assert(sizeof(XModelLodInfo) == 0x1C && offsetof(XModelLodInfo, numsurfs) == 0x4 && offsetof(XModelLodInfo, surfIndex) == 0x6
	&& offsetof(XModelLodInfo, partBits) == 0x8, "XModelLodInfo");
static_assert(sizeof(XBoneInfo) == 0x28 && offsetof(XBoneInfo, offset) == 0x18 && offsetof(XBoneInfo, radiusSquared) == 0x24, "XBoneInfo");
static_assert(sizeof(XModelCollSurf_s) == 0x2C && offsetof(XModelCollSurf_s, mins) == 0x8 && offsetof(XModelCollSurf_s, boneIdx) == 0x20
	&& offsetof(XModelCollSurf_s, contents) == 0x24 && offsetof(XModelCollSurf_s, surfFlags) == 0x28, "XModelCollSurf_s");
static_assert(sizeof(XModelCollTri_s) == 0x30 && offsetof(XModelCollTri_s, svec) == 0x10 && offsetof(XModelCollTri_s, tvec) == 0x20,
	"XModelCollTri_s");
static_assert(sizeof(XSurface) == 0x40 && offsetof(XSurface, deformed) == 0x1 && offsetof(XSurface, vertInfo) == 0x10
	&& offsetof(XSurface, verts0) == 0x1C && offsetof(XSurface, partBits) == 0x30, "XSurface");
static_assert(offsetof(XAnimParts, numframes) == 0xE && offsetof(XAnimParts, boneCount) == 0x12 && offsetof(XAnimParts, names) == 0x30,
	"XAnimParts");
static_assert(offsetof(XAnimInfo, animToModel) == 0x12 && offsetof(XAnimInfo, u) == 0x14 && offsetof(XAnimInfo, state) == 0x18,
	"XAnimInfo");
static_assert(sizeof(XModelNameMap) == 0x4, "XModelNameMap");
static_assert(sizeof(DObjTrace_s) == 0x20 && offsetof(DObjTrace_s, normal) == 0x8 && offsetof(DObjTrace_s, modelIndex) == 0x14
	&& offsetof(DObjTrace_s, boneIndex) == 0x1C, "DObjTrace_s");
static_assert(offsetof(trace_t, fraction) == 0x10 && offsetof(trace_t, surfaceFlags) == 0x14 && offsetof(trace_t, contents) == 0x18
	&& offsetof(trace_t, allsolid) == 0x2E && offsetof(trace_t, startsolid) == 0x2F, "trace_t");
static_assert(sizeof(TraceExtents) == 0x30 && offsetof(TraceExtents, end) == 0x10 && offsetof(TraceExtents, invDelta) == 0x20,
	"TraceExtents");
static_assert(sizeof(gentity_s) == 0x378 && offsetof(gentity_s, handler) == 0x19E, "gentity_s");
static_assert(sizeof(entityHandler_t) == 0x2C && offsetof(entityHandler_t, controller) == 0x20, "entityHandler_t");
static_assert(offsetof(GfxSceneEntity, cull) + offsetof(GfxSceneEntityCull, lods) == 0x48 && offsetof(GfxSceneEntity, skinnedSurfs) == 0x68
	&& offsetof(GfxSceneEntity, gfxEntIndex) == 0x6C && offsetof(GfxSceneEntity, pose) == 0x74, "GfxSceneEntity");
static_assert(sizeof(GfxModelSurfaceInfo) == 0xC && offsetof(GfxModelSurfaceInfo, boneIndex) == 0x4
	&& offsetof(GfxModelSurfaceInfo, gfxEntIndex) == 0x6 && offsetof(GfxModelSurfaceInfo, lightingHandle) == 0x8, "GfxModelSurfaceInfo");
static_assert(sizeof(GfxModelSkinnedSurface) == 0x18 && offsetof(GfxModelSkinnedSurface, xsurf) == 0x4
	&& offsetof(GfxModelSkinnedSurface, info) == 0x8 && offsetof(GfxModelSkinnedSurface, u) == 0x14, "GfxModelSkinnedSurface");
static_assert(sizeof(GfxModelRigidSurface) == 0x38, "GfxModelRigidSurface");
static_assert(sizeof(SkinXModelCmd) == 0x1C && offsetof(SkinXModelCmd, surfacePartBits) == 0x8 && offsetof(SkinXModelCmd, surfCount) == 0x18,
	"SkinXModelCmd");
static_assert(sizeof(GfxSkinCacheEntry) == 0xC && offsetof(GfxSkinCacheEntry, ageCount) == 0xA, "GfxSkinCacheEntry");

namespace
{
	T4M::DObjExt s_dobjExt[DOBJ_POOL_COUNT];
	T4M::DObjExt s_dobjExtNone;

	// Inlined SL_ConvertToString of the vanilla DObj code.
	inline const char* SL_Str(unsigned int stringValue)
	{
		return T4M::MT_NodePtr(SCRIPTINSTANCE_SERVER, stringValue) + 4;
	}

	inline const unsigned int* DupHeader(const DObj_s* obj)
	{
		return obj->duplicateParts ? reinterpret_cast<const unsigned int*>(SL_Str(obj->duplicateParts)) : nullptr;
	}

	inline bool DupTest(const DObj_s* obj, const unsigned int* header, int bone)
	{
		const unsigned int bit = 0x80000000u >> (bone & 31);
		if ((bone >> 5) < 4)
			return (header[bone >> 5] & bit) != 0;
		return (T4M::DObjExtOf(obj)->dup[(bone >> 5) - 4] & bit) != 0;
	}

	inline int DupParent(const unsigned int* header, int bone)
	{
		const unsigned char* pos = reinterpret_cast<const unsigned char*>(header + 4);
		while (pos[0] - 1 != bone)
			pos += 2;
		return pos[1] - 1;
	}

	inline unsigned int& Word(int* lo, unsigned int* hi, int i)
	{
		return i < 4 ? reinterpret_cast<unsigned int*>(lo)[i] : hi[i - 4];
	}

	// XAnimCalcAnimInfo of DObjCalcAnim, grown: CALC_MATS matrices (vanilla 768 = 6 x 128), 256-bit masks.
	constexpr int CALC_MATS = 6 * T4M::DOBJ_MAX_BONES;

	struct CalcAnimInfo
	{
		DObjAnimMat rotTransArray[CALC_MATS];
		unsigned int animPartBits[8];
		unsigned int ignorePartBits[8];
		int words;
	};

	inline void BitSet(int* partBits, int bone)
	{
		partBits[bone >> 5] |= 0x80000000 >> (bone & 31);
	}

	inline bool BitTest(const int* partBits, int bone)
	{
		return (partBits[bone >> 5] & (0x80000000 >> (bone & 31))) != 0;
	}

	// Inlined XModelGetBoneIndex of DObjCreateDuplicateParts.
	inline bool ModelBoneIndex(const XModel* model, unsigned int name, int offset, unsigned char* index)
	{
		const int numBones = static_cast<unsigned char>(model->numBones);
		for (int i = 0; i < numBones; ++i)
		{
			if (model->boneNames[i] == name)
			{
				*index = static_cast<unsigned char>(offset + i);
				return true;
			}
		}
		return false;
	}
}

T4M::DObjExt* T4M::DObjExtOf(const DObj_s* obj)
{
	const ptrdiff_t off = reinterpret_cast<const BYTE*>(obj) - objBuf.get();
	if (off < 0 || off >= DOBJ_POOL_COUNT * static_cast<ptrdiff_t>(sizeof(DObj_s)) || off % sizeof(DObj_s))
	{
		memset(&s_dobjExtNone, 0, sizeof(s_dobjExtNone));
		return &s_dobjExtNone;
	}
	return &s_dobjExt[off / sizeof(DObj_s)];
}

void T4M::DObjSkelBits(const DObj_s* obj, int* out)
{
	memcpy(out, obj->skel.partBits.skel, 16);
	if (DObjMaskWords(obj) == 8)
		memcpy(out + 4, DObjSkelExt(obj)->skel, 16);
	else
		memset(out + 4, 0, 16);
}

T4M::DObjExt* T4M::DObjSkelExt(const DObj_s* obj)
{
	T4M::DObjExt* ext = DObjExtOf(obj);
	if (ext->skelTimeStamp != obj->skel.timeStamp || ext->skelMat != obj->skel.mat)
	{
		memset(ext->anim, 0, sizeof(ext->anim));
		memset(ext->control, 0, sizeof(ext->control));
		memset(ext->skel, 0, sizeof(ext->skel));
		ext->skelTimeStamp = obj->skel.timeStamp;
		ext->skelMat = obj->skel.mat;
	}
	return ext;
}

namespace T4_Reconstructed
{
	// @modified — sub_608D80 DObjCreateDuplicateParts ; cap 128 -> DOBJ_MAX_BONES, duplicate bits >= 128 in DObjExt.
	extern "C" void __cdecl DObjCreateDuplicateParts(DObj_s* obj, DObjModel_s* dobjModels, unsigned int numModels)
	{
		T4M::DObjExt* ext = T4M::DObjExtOf(obj);
		memset(ext, 0, sizeof(*ext));

		unsigned char modelParents[32];
		XModel* models[32];
		int matOffset[32];
		unsigned char dup[16 + 0x200 + 1];
		unsigned int* dupBits = reinterpret_cast<unsigned int*>(dup);
		dupBits[0] = dupBits[1] = dupBits[2] = dupBits[3] = 0;
		unsigned char* pairs = dup + 16;

		int len = 0;
		int boneCount = 0;
		for (unsigned int i = 0; i < numModels; ++i)
		{
			const DObjModel_s* dobjModel = &dobjModels[i];
			XModel* model = dobjModel->model;
			const int boneIndex = boneCount;
			boneCount += static_cast<unsigned char>(model->numBones);
			if (boneCount > T4M::DOBJ_MAX_BONES)
			{
				DObjDumpCreationInfo(dobjModels, numModels);
				Com_Error(1, "\x15" "dobj for xmodel '%s' has more than %d bones (see console for details)",
					models[0]->name, T4M::DOBJ_MAX_BONES);
			}
			modelParents[i] = 0xFF;
			models[i] = model;
			matOffset[i] = boneIndex;
			if (dobjModel->ignoreCollision)
				obj->ignoreCollision |= 1 << i;
			if (!i)
				continue;

			const unsigned int name = dobjModel->boneName;
			if (name && *SL_Str(name))
			{
				int m = static_cast<int>(i) - 1;
				for (; m >= 0; --m)
				{
					if (ModelBoneIndex(models[m], name, matOffset[m], &modelParents[i]))
						break;
				}
				if (m < 0)
					Com_PrintWarning(0x13, "WARNING: Part '%s' not found in model '%s' or any of its descendants\n",
						SL_Str(name), models[0]->name);
				continue;
			}

			const int numBones = static_cast<unsigned char>(model->numBones);
			bool rootMeld = false;
			for (int localBoneIndex = 0; localBoneIndex < numBones; ++localBoneIndex)
			{
				const unsigned int boneName = model->boneNames[localBoneIndex];
				for (int m = static_cast<int>(i) - 1; m >= 0; --m)
				{
					unsigned char parentIndex;
					if (!ModelBoneIndex(models[m], boneName, matOffset[m], &parentIndex))
						continue;
					if (!localBoneIndex)
						rootMeld = true;
					const int index = localBoneIndex + boneIndex;
					pairs[len++] = static_cast<unsigned char>(index + 1);
					T4M::MaskSet(dupBits, ext->dup, index);
					pairs[len++] = static_cast<unsigned char>(parentIndex + 1);
					break;
				}
			}
			if (!rootMeld)
			{
				const unsigned int root = model->boneNames[0];
				Com_PrintWarning(0x13, "WARNING: Attempting to meld model, but root part '%s' of model '%s' not found in model '%s' or any of its descendants\n",
					root ? SL_Str(root) : nullptr, model->name, models[0]->name);
			}
		}

		obj->numModels = static_cast<unsigned char>(numModels);
		obj->numBones = static_cast<unsigned char>(boneCount);
		const unsigned short node = MT_AllocIndex(SCRIPTINSTANCE_SERVER, numModels * 5);
		XModel** dst = reinterpret_cast<XModel**>(T4M::MT_NodePtr(SCRIPTINSTANCE_SERVER, node));
		obj->models = dst;
		ext->entnum = obj->entnum;
		ext->models = dst;
		Sys_MemCpy(dst, models, numModels * 4);
		Sys_MemCpy(reinterpret_cast<BYTE*>(dst) + numModels * 4, modelParents, numModels);

		if (!len)
		{
			obj->duplicatePartsSize = 0x11;
			obj->duplicateParts = *g_empty;
			return;
		}
		if (len > 0xEE)
			Com_Error(1, "\x15" "dobj for xmodel '%s' melds more than %d bones", models[0]->name, 0xEE / 2);
		pairs[len] = 0;
		const unsigned char size = static_cast<unsigned char>(len + 0x11);
		obj->duplicatePartsSize = size;
		obj->duplicateParts = static_cast<unsigned short>(
			SL_GetStringOfSize(SCRIPTINSTANCE_SERVER, reinterpret_cast<const char*>(dup), 0, size));
	}

	// @modified — sub_6090D0 DObjGetHierarchyBits ; 256-bit masks.
	extern "C" void __cdecl DObjGetHierarchyBits(const DObj_s* obj, int boneIndex, int* partBits)
	{
		for (int i = 0; i < T4M::DObjMaskWords(obj); ++i)
			partBits[i] = 0;

		const int numModels = obj->numModels;
		const unsigned int* dupHeader = DupHeader(obj);
		XModel** models = obj->models;
		const unsigned char* modelParents = reinterpret_cast<const unsigned char*>(&models[numModels]);

		int startIndex[33];
		int newBoneIndex = 0;
		XModel* subModel = nullptr;
		int j = 0;
		for (; j < numModels; ++j)
		{
			startIndex[j] = newBoneIndex;
			subModel = models[j];
			newBoneIndex = startIndex[j] + static_cast<unsigned char>(subModel->numBones);
			if (newBoneIndex > boneIndex)
				break;
		}
		if (j == numModels)
			return;

		partBits[0] = static_cast<int>(0x80000000);
		const unsigned char* parentList = reinterpret_cast<const unsigned char*>(subModel->parentList);
		int localBoneIndex = boneIndex - startIndex[j];
		for (;;)
		{
			BitSet(partBits, boneIndex);
			if (DupTest(obj, dupHeader, boneIndex))
			{
				boneIndex = DupParent(dupHeader, boneIndex);
			}
			else
			{
				const int parentIndex = localBoneIndex - static_cast<unsigned char>(subModel->numRootBones);
				if (parentIndex >= 0)
				{
					boneIndex -= parentList[parentIndex];
					localBoneIndex = boneIndex - startIndex[j];
					continue;
				}
				boneIndex = modelParents[j];
				if (boneIndex == 0xFF)
					return;
			}
			do
			{
				--j;
				localBoneIndex = boneIndex - startIndex[j];
			} while (localBoneIndex < 0);
			subModel = models[j];
			parentList = reinterpret_cast<const unsigned char*>(subModel->parentList);
		}
	}

	// @modified — sub_60C290 DObjCompleteHierarchyBits ; 256-bit masks.
	extern "C" void __cdecl DObjCompleteHierarchyBits(const DObj_s* obj, int* partBits)
	{
		int objBoneIndex = obj->numBones - 1;
		const int numModels = obj->numModels;
		const unsigned int* dupHeader = DupHeader(obj);
		XModel** models = obj->models;
		const unsigned char* modelParents = reinterpret_cast<const unsigned char*>(&models[numModels]);

		int startIndex[33];
		int newBoneIndex = 0;
		XModel* subModel = nullptr;
		int j = 0;
		for (; j < numModels; ++j)
		{
			startIndex[j] = newBoneIndex;
			subModel = models[j];
			newBoneIndex = startIndex[j] + static_cast<unsigned char>(subModel->numBones);
			if (newBoneIndex > objBoneIndex)
				break;
		}

		partBits[0] |= 0x80000000;
		const unsigned char* parentList = reinterpret_cast<const unsigned char*>(subModel->parentList);
		for (;;)
		{
			const int localBoneIndex = objBoneIndex - startIndex[j];
			if (localBoneIndex < 0)
			{
				if (--j < 0)
					return;
				subModel = models[j];
				parentList = reinterpret_cast<const unsigned char*>(subModel->parentList);
				continue;
			}
			if (!BitTest(partBits, objBoneIndex))
			{
				--objBoneIndex;
				continue;
			}
			int parent;
			if (DupTest(obj, dupHeader, objBoneIndex))
			{
				parent = DupParent(dupHeader, objBoneIndex);
			}
			else
			{
				const int parentIndex = localBoneIndex - static_cast<unsigned char>(subModel->numRootBones);
				if (parentIndex >= 0)
				{
					parent = objBoneIndex - parentList[parentIndex];
				}
				else
				{
					parent = modelParents[j];
					if (parent == 0xFF)
					{
						--objBoneIndex;
						continue;
					}
				}
			}
			BitSet(partBits, parent);
			--objBoneIndex;
		}
	}
}

namespace T4_Reconstructed
{
	// @modified — sub_613AE0 DObjCalcAnim ; 256-bit masks, CALC_MATS calc buffer, unmapped-bone slot 255 above 128 bones.
	extern "C" void __cdecl DObjCalcAnim(const DObj_s* obj, int* partBits)
	{
		CalcAnimInfo info;
		T4M::DObjExt* ext = T4M::DObjSkelExt(obj);
		const int words = T4M::DObjMaskWords(obj);
		int* animLo = const_cast<int*>(obj->skel.partBits.anim);

		bool finished = true;
		for (int i = 0; i < 8; ++i)
		{
			if (i >= words)
			{
				info.animPartBits[i] = 0xFFFFFFFF;
				continue;
			}
			info.animPartBits[i] = ~partBits[i] | Word(animLo, ext->anim, i);
			if (info.animPartBits[i] != 0xFFFFFFFF)
				finished = false;
		}
		if (finished)
			return;

		for (int i = 0; i < words; ++i)
			Word(animLo, ext->anim, i) |= partBits[i];
		for (int i = 0; i < 8; ++i)
			info.ignorePartBits[i] = info.animPartBits[i];
		info.words = words;

		XAnimTree_s* tree = obj->tree;
		if (tree && tree->children)
		{
			info.ignorePartBits[words == 8 ? 7 : 3] |= 1;
			XAnimCalc(obj, &g_xAnimInfo[tree->children], 1.0f, 1, 0, &info, 0, obj->skel.mat);
		}

		DObjAnimMat* mat = obj->skel.mat;
		XModel** models = obj->models;
		int boneIndex = 0;
		for (int j = 0; j < obj->numModels; ++j)
		{
			const XModel* model = models[j];
			const int numRootBones = static_cast<unsigned char>(model->numRootBones);
			for (int n = 0; n < numRootBones; ++n, ++mat, ++boneIndex)
			{
				if (T4M::MaskTest(info.animPartBits, info.animPartBits + 4, boneIndex))
					continue;
				mat->quat[0] = 0.0f;
				mat->quat[1] = 0.0f;
				mat->quat[2] = 0.0f;
				mat->quat[3] = 1.0f;
				mat->trans[0] = 0.0f;
				mat->trans[1] = 0.0f;
				mat->trans[2] = 0.0f;
				mat->transWeight = 0.0f;
			}
			const __int16* quats = model->quats;
			const int numNonRootBones = static_cast<unsigned char>(model->numBones) - numRootBones;
			for (int n = 0; n < numNonRootBones; ++n, ++mat, ++boneIndex, quats += 4)
			{
				if (T4M::MaskTest(info.animPartBits, info.animPartBits + 4, boneIndex))
					continue;
				const float scale = 1.0f / 32767.0f;
				mat->quat[0] = static_cast<float>(quats[0]) * scale;
				mat->quat[1] = static_cast<float>(quats[1]) * scale;
				mat->quat[2] = static_cast<float>(quats[2]) * scale;
				mat->quat[3] = static_cast<float>(quats[3]) * scale;
				mat->trans[0] = 0.0f;
				mat->trans[1] = 0.0f;
				mat->trans[2] = 0.0f;
				mat->transWeight = 0.0f;
			}
		}
	}

	// @modified — sub_612E00 XAnimCalcLeaf ; anim -> model bits >= 128 rebuilt from the index list.
	extern "C" void __cdecl XAnimCalcLeaf(XAnimInfo* info, void* calcInfo, float weightScale, DObjAnimMat* rotTransArray)
	{
		CalcAnimInfo* animInfo = static_cast<CalcAnimInfo*>(calcInfo);
		const XAnimParts* parts = info->u.parts;
		const unsigned char* animToModel = info->animToModel
			? reinterpret_cast<const unsigned char*>(SL_Str(info->animToModel)) : nullptr;
		const unsigned int* animBits = reinterpret_cast<const unsigned int*>(animToModel);
		for (int i = 0; i < 4; ++i)
			animInfo->animPartBits[i] |= animBits[i] & ~animInfo->ignorePartBits[i];
		if (animInfo->words == 8)
		{
			const int count = animToModel[16];
			for (int k = 0; k < count; ++k)
			{
				const int bone = animToModel[17 + k];
				if (bone < 128 || bone == 0xFF)
					continue;
				const unsigned int bit = 0x80000000u >> (bone & 31);
				if (!(animInfo->ignorePartBits[bone >> 5] & bit))
					animInfo->animPartBits[bone >> 5] |= bit;
			}
		}

		const unsigned char* indices = animToModel + 0x11;
		const float time = info->state.currentAnimTime;
		if (time == 1.0f || !parts->numframes)
			XAnimCalcNonLoopEnd(parts, indices, weightScale, rotTransArray, animInfo->ignorePartBits);
		else if (parts->numframes < 0x100)
			XAnimCalcParts("XAnimCalcParts_u8", parts, indices, rotTransArray, animInfo->ignorePartBits, time, weightScale);
		else
			XAnimCalcParts("XAnimCalcParts_u16", parts, indices, rotTransArray, animInfo->ignorePartBits, time, weightScale);
	}

	// @modified — sub_60CC40 XAnimGetAnimMap ; unmapped bones -> 255 above 128 bones, header bits < 128 only.
	extern "C" unsigned int __cdecl XAnimGetAnimMap(const XAnimParts* parts, const XModelNameMap* modelMap)
	{
		struct
		{
			unsigned int partBits[4];
			unsigned char boneCount;
			unsigned char boneIndex[256];
		} animToModel;

		int maxIndex = -1;
		for (int h = 0; h < 256; ++h)
		{
			if (modelMap[h].name && modelMap[h].index > maxIndex)
				maxIndex = modelMap[h].index;
		}
		const unsigned char unmapped = maxIndex >= 128 ? 0xFF : 0x7F;

		animToModel.partBits[0] = animToModel.partBits[1] = animToModel.partBits[2] = animToModel.partBits[3] = 0;
		const int boneCount = static_cast<unsigned char>(parts->boneCount[9]);
		const unsigned __int16* partNames = parts->names;
		for (int partIndex = 0; partIndex < boneCount; ++partIndex)
		{
			const unsigned int partName = partNames[partIndex];
			unsigned int hash = partName & 0xFF;
			for (;;)
			{
				if (!modelMap[hash].name)
				{
					animToModel.boneIndex[partIndex] = unmapped;
					break;
				}
				if (partName == modelMap[hash].name)
				{
					const unsigned int boneIndex = modelMap[hash].index;
					animToModel.boneIndex[partIndex] = static_cast<unsigned char>(boneIndex);
					if (boneIndex < 128)
						animToModel.partBits[boneIndex >> 5] |= 0x80000000u >> (boneIndex & 31);
					break;
				}
				hash = (hash + 1) & 0xFF;
			}
		}
		animToModel.boneCount = static_cast<unsigned char>(boneCount);
		return SL_GetStringOfSize(SCRIPTINSTANCE_SERVER, reinterpret_cast<const char*>(&animToModel), 0, boneCount + 0x11);
	}

	// @modified — sub_609820 DObjUnarchive ; bones >= 128 hidden before the archive stay hidden.
	extern "C" void __cdecl DObjUnarchive(DObj_s* obj)
	{
		T4M::DObjExt* ext = T4M::DObjExtOf(obj);
		DObjArchive_s archive;
		memcpy(&archive, obj, sizeof(archive));

		unsigned int hideHi[4] = { 0, 0, 0, 0 };
		if (ext->entnum == archive.entnum && ext->models == archive.models)
			memcpy(hideHi, ext->hide, sizeof(hideHi));

		DObjModel_s dobjModels[32];
		const unsigned int numModels = archive.numModels;
		for (unsigned int i = 0; i < numModels; ++i)
		{
			dobjModels[i].boneName = archive.boneNames[i];
			dobjModels[i].model = archive.models[i];
			dobjModels[i].ignoreCollision = (archive.ignoreCollision & (1u << i)) != 0;
		}
		const int node = static_cast<int>(reinterpret_cast<char*>(archive.models) - T4M::MT_NodePtr(SCRIPTINSTANCE_SERVER, 0)) /
		                 static_cast<int>(T4M::mtNodeSize);
		MT_FreeIndex(numModels * 5, SCRIPTINSTANCE_SERVER, node);
		DObjCreate(dobjModels, numModels, archive.tree, obj, archive.entnum);
		if (archive.flags & 1)
			obj->flags |= 1;
		if ((archive.flags >> 1) & 1)
			obj->flags |= 2;
		memcpy(obj->hidePartBits, archive.hidePartBits, sizeof(obj->hidePartBits));
		obj->localClientIndex = archive.localClientIndex;
		memcpy(ext->hide, hideHi, sizeof(hideHi));
	}

	// @modified — sub_60B790 DObjCalcSkel ; 256-bit masks.
	extern "C" void __cdecl DObjCalcSkel(const DObj_s* obj, int* partBits)
	{
		DSkel* skel = const_cast<DSkel*>(&obj->skel);
		T4M::DObjExt* ext = T4M::DObjSkelExt(obj);
		const int words = T4M::DObjMaskWords(obj);

		int ignorePartBits[8];
		int calcPartBits[8] = {};
		int controlPartBits[8] = {};
		bool finished = true;
		for (int i = 0; i < words; ++i)
		{
			ignorePartBits[i] = ~partBits[i] | Word(skel->partBits.skel, ext->skel, i);
			if (ignorePartBits[i] != -1)
				finished = false;
		}
		if (finished)
			return;

		DObjCalcAnim(obj, partBits);

		const unsigned int* dupHeader = DupHeader(obj);
		for (int i = 0; i < words; ++i)
		{
			Word(skel->partBits.skel, ext->skel, i) |= partBits[i];
			controlPartBits[i] = Word(skel->partBits.control, ext->control, i);
			const unsigned int dup = i < 4 ? dupHeader[i] : ext->dup[i - 4];
			calcPartBits[i] = ~(dup | ignorePartBits[i]);
		}

		const unsigned char* pos = reinterpret_cast<const unsigned char*>(dupHeader + 4);
		const int numModels = obj->numModels;
		XModel** models = obj->models;
		const unsigned char* modelParents = reinterpret_cast<const unsigned char*>(&models[numModels]);
		int boneIndex = 0;
		for (int j = 0; j < numModels; ++j)
		{
			const XModel* model = models[j];
			const unsigned int modelParent = modelParents[j];
			pos = CalcSkelDuplicateBones(model, skel, boneIndex, pos);
			if (modelParent == 0xFF)
				CalcSkelRootBonesNoParentOrDuplicate(model, skel, boneIndex, calcPartBits);
			else
				CalcSkelRootBonesWithParent(model, skel, boneIndex, modelParent, calcPartBits, controlPartBits);
			CalcSkelNonRootBones(model, skel, boneIndex + static_cast<unsigned char>(model->numRootBones),
				calcPartBits, controlPartBits);
			boneIndex += static_cast<unsigned char>(model->numBones);
		}
	}
}

namespace
{
	// Trampolines of the "skeleton up to date?" functions, wrapped below.
	uintptr_t s_clSkelForBones;
	uintptr_t s_clSkelForBone;
	uintptr_t s_svSkelForBone;
	uintptr_t s_svSkelForBones;

	inline unsigned int* AnimWord(DObj_s* obj, int bone)
	{
		return (bone >> 5) < 4 ? reinterpret_cast<unsigned int*>(&obj->skel.partBits.anim[bone >> 5])
			: &T4M::DObjSkelExt(obj)->anim[(bone >> 5) - 4];
	}

	inline unsigned int* ControlWord(DObj_s* obj, int bone)
	{
		return (bone >> 5) < 4 ? reinterpret_cast<unsigned int*>(&obj->skel.partBits.control[bone >> 5])
			: &T4M::DObjSkelExt(obj)->control[(bone >> 5) - 4];
	}

	inline unsigned int* SkelWord(DObj_s* obj, int bone)
	{
		return (bone >> 5) < 4 ? reinterpret_cast<unsigned int*>(&obj->skel.partBits.skel[bone >> 5])
			: &T4M::DObjSkelExt(obj)->skel[(bone >> 5) - 4];
	}

	// Bones 128+ requested in partBits but not in skel yet.
	inline bool HighBonesMissing(const DObj_s* obj, const int* partBits)
	{
		if (T4M::DObjMaskWords(obj) != 8)
			return false;
		const T4M::DObjExt* ext = T4M::DObjSkelExt(obj);
		for (int i = 4; i < 8; ++i)
		{
			if (partBits[i] & ~ext->skel[i - 4])
				return true;
		}
		return false;
	}
}

namespace T4_Reconstructed
{
	// @modified — sub_60BEF0 DObjSetRotTransIndex ; 256-bit masks.
	extern "C" bool __cdecl DObjSetRotTransIndex(DObj_s* obj, const int* partBits, int boneIndex)
	{
		if (boneIndex < 0 || boneIndex >= obj->numBones)
			return false;
		const unsigned int bit = 0x80000000u >> (boneIndex & 31);
		if (!(partBits[boneIndex >> 5] & bit))
			return true;
		unsigned int* anim = AnimWord(obj, boneIndex);
		if (*anim & bit)
			return false;
		*SkelWord(obj, boneIndex) |= bit;
		*anim |= bit;
		return true;
	}

	// @modified — sub_60BF30 DObjSetControlTagAngles ; 256-bit masks.
	extern "C" void __cdecl DObjSetControlTagAngles(DObj_s* obj, int* partBits, unsigned int boneIndex, float* angles)
	{
		if (boneIndex >= 0xFE)
			return;
		const unsigned int bit = 0x80000000u >> (boneIndex & 31);
		if (!(partBits[boneIndex >> 5] & bit))
			return;
		unsigned int* anim = AnimWord(obj, boneIndex);
		if (*anim & bit)
			return;
		*ControlWord(obj, boneIndex) |= bit;
		*anim |= bit;
		DObjSetLocalTagInternal(obj, boneIndex, vec3_origin, angles);
	}

	// @modified — sub_60C050 DObjSetLocalTag ; 256-bit masks.
	extern "C" void __cdecl DObjSetLocalTag(DObj_s* obj, int* partBits, int boneIndex, const float* trans, const float* angles)
	{
		const unsigned int bit = 0x80000000u >> (boneIndex & 31);
		if (!(partBits[boneIndex >> 5] & bit))
			return;
		unsigned int* anim = AnimWord(obj, boneIndex);
		if (*anim & bit)
			return;
		*anim |= bit;
		DObjSetLocalTagInternal(obj, boneIndex, trans, angles);
	}

	// @modified — sub_60BC20 DObjGetSurfaces ; 256-bit masks.
	extern "C" int __cdecl DObjGetSurfaces(const DObj_s* obj, int* partBits, const char* lods)
	{
		const int words = T4M::DObjMaskWords(obj);
		XModel** models = obj->models;
		const XModel* model = models[0];
		int boneIndex = static_cast<unsigned char>(model->numBones);
		int surfaceCount = 0;
		if (lods[0] >= 0)
		{
			const XModelLodInfo& lodInfo = model->lodInfo[lods[0]];
			surfaceCount = lodInfo.numsurfs;
			for (int k = 0; k < 4; ++k)
				partBits[k] = lodInfo.partBits[k];
		}
		else
		{
			for (int k = 0; k < 4; ++k)
				partBits[k] = 0;
		}
		for (int k = 4; k < words; ++k)
			partBits[k] = 0;

		for (int j = 1; j < obj->numModels; ++j)
		{
			model = models[j];
			if (lods[j] >= 0)
			{
				const XModelLodInfo& lodInfo = model->lodInfo[lods[j]];
				surfaceCount += lodInfo.numsurfs;
				const int high = boneIndex >> 5;
				const int low = boneIndex & 31;
				for (int k = 0; k < 4; ++k)
				{
					const unsigned int bits = lodInfo.partBits[k];
					if (high + k < words)
						partBits[high + k] |= low ? bits >> low : bits;
					if (low && high + k + 1 < words)
						partBits[high + k + 1] |= bits << (32 - low);
				}
			}
			boneIndex += static_cast<unsigned char>(model->numBones);
		}
		return surfaceCount;
	}
}

namespace T4_Reconstructed
{
	// @modified — sub_6D3C20 R_MarkUtil_GetDObjAnimMatAndHideParts ; 256-bit bone masks.
	extern "C" void __cdecl R_MarkUtil_GetDObjAnimMatAndHideParts(DObj_s* obj, unsigned int* hidePartBits, const cpose_t* pose, DObjAnimMat** pMat)
	{
		int partBits[8];
		char lods[32] = {};
		DObjGetSurfaces(obj, partBits, lods);
		DObjAnimMat* mat = T4M::CG_DObjCalcPose(pose, obj, partBits);
		memcpy(hidePartBits, obj->hidePartBits, sizeof(obj->hidePartBits));
		*pMat = mat;
	}

	// @modified — sub_6D3C80 R_MarkFragments_SceneDObjs ; MarkInfo sceneDObjsCollided (12-byte records at +0x13C,
	// count at +0x2BC), 256-bit bone masks, 8-word hidden-part buffer for sub_6D3AA0.
	extern "C" bool __cdecl R_MarkFragments_SceneDObjs(BYTE* markInfo)
	{
		const int count = *reinterpret_cast<int*>(markInfo + 0x2BC);
		const BYTE* record = markInfo + 0x13C;
		for (int i = 0; i < count; ++i, record += 12)
		{
			DObj_s* obj = *reinterpret_cast<DObj_s* const*>(record);
			const cpose_t* pose = *reinterpret_cast<const cpose_t* const*>(record + 4);
			const unsigned short drawId = *reinterpret_cast<const unsigned short*>(record + 8);

			int partBits[8];
			char lods[32] = {};
			DObjGetSurfaces(obj, partBits, lods);
			DObjAnimMat* boneMatrix = T4M::CG_DObjCalcPose(pose, obj, partBits);

			unsigned int hidePartBits[8];
			memcpy(hidePartBits, obj->hidePartBits, 16);
			memcpy(hidePartBits + 4, T4M::DObjExtOf(obj)->hide, 16);

			int boneIndex = 0;
			for (int j = 0; j < obj->numModels; ++j)
			{
				unsigned char drawInfo[8] = {};
				drawInfo[3] = static_cast<unsigned char>(j | 0xC0);
				*reinterpret_cast<unsigned short*>(drawInfo + 4) = drawId;
				const XModel* model = obj->models[j];
				if (!R_MarkFragments_AnimatedXModel(markInfo, model, hidePartBits, boneIndex, boneMatrix + boneIndex, drawInfo))
					return false;
				boneIndex += static_cast<unsigned char>(model->numBones);
			}
		}
		return true;
	}

	// @modified — sub_72F0B0 R_UpdateSceneEntBounds (CoD4 r_model_pose.cpp) ; 256-bit bone masks,
	// bone info for DOBJ_MAX_BONES bones (vanilla boneInfoArray[128]), R_DObjCalcPose (sub_72F070) inlined.
	extern "C" DObjAnimMat* __cdecl R_UpdateSceneEntBounds(GfxSceneEntity* sceneEnt, GfxSceneEntity** pLocalSceneEnt,
		DObj_s** pObj, int waitForCullState)
	{
		volatile long* state = reinterpret_cast<volatile long*>(&sceneEnt->cull.state);
		if (_InterlockedCompareExchange(state, 1, 0))
		{
			*pLocalSceneEnt = nullptr;
			if (!waitForCullState)
				return nullptr;
			long s;
			do
			{
				s = *state;
			} while (s == 1);
			if (s == 4)
				return nullptr;
			*pLocalSceneEnt = sceneEnt;
			DObj_s* obj = sceneEnt->obj;
			*pObj = obj;
			return obj->skel.mat;
		}

		DObj_s* obj = sceneEnt->obj;
		*pLocalSceneEnt = sceneEnt;
		*pObj = obj;
		DObjGetSurfaceData(obj, sceneEnt->placement.base.origin, sceneEnt->placement.scale, sceneEnt->cull.lods);

		int partBits[8];
		DObjAnimMat* boneMatrix = nullptr;
		// CSV name dvar_singlethreadRender; CoD4 tests useFastFile here.
		if (((*dvar_singlethreadRender)->current.boolean || !DObjBad(obj))
			&& obj->models
			&& DObjGetSurfaces(obj, partBits, sceneEnt->cull.lods))
		{
			int completePartBits[8];
			memcpy(completePartBits, partBits, sizeof(completePartBits));
			boneMatrix = T4M::CG_DObjCalcPose(sceneEnt->pose, obj, completePartBits);
		}
		if (!boneMatrix)
		{
			*state = 4;
			return nullptr;
		}

		float mins[3] = { 131072.0f, 131072.0f, 131072.0f };
		float maxs[3] = { -131072.0f, -131072.0f, -131072.0f };
		XBoneInfo* boneInfoArray[T4M::DOBJ_MAX_BONES];
		DObjGetBoneInfo(obj, boneInfoArray);
		const float* viewOffset = scene_viewOffset;
		const int boneCount = obj->numBones;
		for (int boneIndex = 0; boneIndex < boneCount; ++boneIndex)
		{
			if (!(partBits[boneIndex >> 5] & (0x80000000u >> (boneIndex & 31))))
				continue;
			DObjSkelMat boneAxis;
			ConvertQuatToSkelMat(&boneMatrix[boneIndex], &boneAxis);
			const XBoneInfo* boneInfo = boneInfoArray[boneIndex];
			for (int k = 0; k < 3; ++k)
			{
				const float origin = boneAxis.origin[k] + viewOffset[k];
				float vmin = origin;
				float vmax = origin;
				for (int j = 0; j < 3; ++j)
				{
					const float a = boneAxis.axis[j][k];
					vmin = (a < 0.0f ? boneInfo->bounds[1][j] : boneInfo->bounds[0][j]) * a + vmin;
					vmax = (a < 0.0f ? boneInfo->bounds[0][j] : boneInfo->bounds[1][j]) * a + vmax;
				}
				if (mins[k] > vmin)
					mins[k] = vmin;
				if (!(maxs[k] > vmax))
					maxs[k] = vmax;
			}
		}
		for (int k = 0; k < 3; ++k)
		{
			sceneEnt->cull.mins[k] = mins[k];
			sceneEnt->cull.maxs[k] = maxs[k];
		}
		*state = 2;
		return boneMatrix;
	}
}

namespace T4M
{
	// @wrapper — sub_478B80 CL_DObjCreateSkelForBones, then the bones 128+ the vanilla check cannot see.
	extern "C" int __cdecl CL_DObjCreateSkelForBones_BoneLimit(DObj_s* obj, int* partBits, DObjAnimMat** pMatOut)
	{
		const uintptr_t fn = s_clSkelForBones;
		int result;
		__asm
		{
			push pMatOut
			push partBits
			mov  esi, obj
			call fn
			add  esp, 8
			mov  result, eax
		}
		if (result && *pMatOut && HighBonesMissing(obj, partBits))
			return 0;
		return result;
	}

	// @wrapper — sub_5A97F0 SV_DObjCreateSkelForBones, then the bones 128+.
	extern "C" int __cdecl SV_DObjCreateSkelForBones_BoneLimit(DObj_s* obj, int* partBits)
	{
		const uintptr_t fn = s_svSkelForBones;
		int result;
		__asm
		{
			mov  eax, obj
			mov  edx, partBits
			call fn
			mov  result, eax
		}
		if (result && HighBonesMissing(obj, partBits))
			return 0;
		return result;
	}

	// For a bone 128+, the vanilla test reads past skel.partBits.skel: answer from DObjExt when the
	// call found the skeleton already allocated (timeStamp and mat unchanged).
	inline int SkelForBone(uintptr_t fn, DObj_s* obj, int boneIndex)
	{
		const int vanillaBone = boneIndex < 128 ? boneIndex : 0;
		const int timeStamp = obj->skel.timeStamp;
		DObjAnimMat* mat = obj->skel.mat;
		int result;
		__asm
		{
			mov  esi, obj
			mov  edx, vanillaBone
			call fn
			mov  result, eax
		}
		if (boneIndex < 128 || !mat || obj->skel.timeStamp != timeStamp || obj->skel.mat != mat)
			return result;
		return (*SkelWord(obj, boneIndex) & (0x80000000u >> (boneIndex & 31))) != 0;
	}

	// @wrapper — sub_63B380 CL_DObjCreateSkelForBone ; bones 128+.
	extern "C" int __cdecl CL_DObjCreateSkelForBone_BoneLimit(DObj_s* obj, int boneIndex)
	{
		return SkelForBone(s_clSkelForBone, obj, boneIndex);
	}

	// @wrapper — sub_5A9790 SV_DObjCreateSkelForBone ; bones 128+.
	extern "C" int __cdecl SV_DObjCreateSkelForBone_BoneLimit(DObj_s* obj, int boneIndex)
	{
		return SkelForBone(s_svSkelForBone, obj, boneIndex);
	}
}

namespace
{
	// sub_60BA80 DObjCalcBaseSkel (only caller: DObjGetBasePoseMatrix) ; 256-bit masks.
	void DObjCalcBaseSkel(const DObj_s* obj, DObjAnimMat* mat, int* partBits)
	{
		const int words = T4M::DObjMaskWords(obj);
		DSkel skel = {};
		memcpy(skel.partBits.anim, partBits, 16);
		memcpy(skel.partBits.skel, partBits, 16);
		skel.mat = mat;

		int ignorePartBits[8];
		for (int i = 0; i < words; ++i)
			ignorePartBits[i] = ~partBits[i];
		DObjCalcBaseAnim(obj, mat, partBits);

		const unsigned int* dupHeader = DupHeader(obj);
		int calcPartBits[8] = {};
		int controlPartBits[8] = {};
		for (int i = 0; i < words; ++i)
		{
			const unsigned int dup = i < 4 ? dupHeader[i] : T4M::DObjExtOf(obj)->dup[i - 4];
			calcPartBits[i] = ~(dup | ignorePartBits[i]);
		}

		const unsigned char* pos = reinterpret_cast<const unsigned char*>(dupHeader + 4);
		XModel** models = obj->models;
		const unsigned char* modelParents = reinterpret_cast<const unsigned char*>(&models[obj->numModels]);
		int boneIndex = 0;
		for (int j = 0; j < obj->numModels; ++j)
		{
			const XModel* model = models[j];
			const unsigned int modelParent = modelParents[j];
			pos = CalcSkelDuplicateBones(model, &skel, boneIndex, pos);
			if (modelParent == 0xFF)
				CalcSkelRootBonesNoParentOrDuplicate(model, &skel, boneIndex, calcPartBits);
			else
				CalcSkelRootBonesWithParent(model, &skel, boneIndex, modelParent, calcPartBits, controlPartBits);
			CalcSkelNonRootBones(model, &skel, boneIndex + static_cast<unsigned char>(model->numRootBones),
				calcPartBits, controlPartBits);
			boneIndex += static_cast<unsigned char>(model->numBones);
		}
	}
}

namespace T4_Reconstructed
{
	// @modified — sub_60A880 DObjGetBasePoseMatrix (ragdolls) ; mat[DOBJ_MAX_BONES] (vanilla 128), 256-bit masks.
	extern "C" void __cdecl DObjGetBasePoseMatrix(const DObj_s* obj, unsigned char boneIndex, DObjAnimMat* outMat)
	{
		const XModel* model = obj->models[0];
		if (boneIndex < static_cast<unsigned char>(model->numBones))
		{
			memcpy(outMat, &model->baseMat[boneIndex], sizeof(DObjAnimMat));
			return;
		}
		DObjAnimMat mat[T4M::DOBJ_MAX_BONES];
		int partBits[8] = {};
		T4_Reconstructed::DObjGetHierarchyBits(obj, boneIndex, partBits);
		DObjCalcBaseSkel(obj, mat, partBits);
		memcpy(outMat, &mat[boneIndex], sizeof(DObjAnimMat));
	}

	// @modified — sub_54DE80 G_DObjCalcBone ; partBits[8] (vanilla 4).
	extern "C" void __cdecl G_DObjCalcBone(const gentity_s* ent, int boneIndex)
	{
		const unsigned short slot = serverObjMap[ent->s.number];
		DObj_s* obj = slot ? reinterpret_cast<DObj_s*>(objBuf.get() + static_cast<short>(slot) * sizeof(DObj_s)) : nullptr;
		if (T4M::SV_DObjCreateSkelForBone_BoneLimit(obj, boneIndex))
			return;
		int partBits[8] = {};
		T4_Reconstructed::DObjGetHierarchyBits(obj, boneIndex, partBits);
		const auto controller = entityHandlers[ent->handler].controller;
		if (controller)
			controller(ent, partBits);
		T4_Reconstructed::DObjCalcSkel(obj, partBits);
	}
}

// ── Traces against a DObj ────────────────────────────────────────────────────────────────
// The vanilla trace callers (sub_46CD20, sub_5711D0, sub_54E3F0, sub_5AB060, sub_5AB790, sub_5037F0)
// hold int partBits[4] and stay vanilla: their entry points into the DObj code keep that contract,
// and above 128 bones G_DObjCalcPose / CG_DObjCalcPose compute every bone 128+.

static uintptr_t s_dobjTraceline;
static uintptr_t s_dobjGeomTraceline;
static uintptr_t s_xmodelDebugBoxes;

namespace
{
	// sub_609A00 DObjTracelinePartBits ; 256-bit masks.
	void TracelinePartBits8(const DObj_s* obj, int* partBits)
	{
		const int words = T4M::DObjMaskWords(obj);
		for (int i = 0; i < words; ++i)
			partBits[i] = 0;
		const unsigned int* hideHi = T4M::DObjExtOf(obj)->hide;
		XModel** models = obj->models;
		const unsigned int numModels = obj->numModels;
		int globalBoneIndex = 0;
		for (unsigned int j = 0; j < numModels; ++j)
		{
			const XModel* model = models[j];
			const int size = static_cast<unsigned char>(model->numBones);
			if (obj->ignoreCollision & (1u << j))
			{
				globalBoneIndex += size;
				continue;
			}
			for (int k = 0; k < size; ++k, ++globalBoneIndex)
			{
				const XBoneInfo* boneInfo = &model->boneInfo[k];
				if (!*reinterpret_cast<const int*>(&boneInfo->radiusSquared) || 4.0f > boneInfo->radiusSquared)
					continue;
				if (!T4M::MaskTest(obj->hidePartBits, hideHi, globalBoneIndex))
					BitSet(partBits, globalBoneIndex);
			}
		}
		T4_Reconstructed::DObjCompleteHierarchyBits(obj, partBits);
	}

	// sub_619B30 XModelTraceLineAnimatedPartBits ; 256-bit masks (vanilla reads a 4-word copy of hidePartBits).
	void XModelTraceLineAnimatedPartBits(const DObj_s* obj, unsigned int modelIndex, int baseBoneIndex, int contentmask, int* partBits)
	{
		const XModel* model = obj->models[modelIndex];
		if (model->collLod < 0)
			return;
		const unsigned int* hideHi = T4M::DObjExtOf(obj)->hide;
		for (unsigned int i = 0; i < static_cast<unsigned int>(model->numCollSurfs); ++i)
		{
			const XModelCollSurf_s* csurf = &model->collSurfs[i];
			if (!(csurf->contents & contentmask))
				continue;
			const int bone = csurf->boneIdx + baseBoneIndex;
			if (!T4M::MaskTest(obj->hidePartBits, hideHi, bone))
				BitSet(partBits, bone);
		}
	}

	// sub_60A6A0 DObjGeomTracelinePartBits ; 256-bit masks.
	void GeomTracelinePartBits8(const DObj_s* obj, int contentmask, int* partBits)
	{
		const int words = T4M::DObjMaskWords(obj);
		for (int i = 0; i < words; ++i)
			partBits[i] = 0;
		XModel** models = obj->models;
		const unsigned int numModels = obj->numModels;
		int boneIndex = 0;
		for (unsigned int i = 0; i < numModels; ++i)
		{
			const XModel* model = models[i];
			XModelTraceLineAnimatedPartBits(obj, i, boneIndex, contentmask, partBits);
			boneIndex += static_cast<unsigned char>(model->numBones);
		}
		T4_Reconstructed::DObjCompleteHierarchyBits(obj, partBits);
	}

	// sub_609C20 DObjTraceline, run above 128 bones only: classificationArray[256] (vanilla 128 on the
	// stack), hidden bones 128+ from DObjExt. Float operations in the vanilla order.
	void DObjTraceline256(DObj_s* obj, const float* start, const float* end, const unsigned char* priorityMap, DObjTrace_s* trace)
	{
		trace->surfaceflags = 0;
		trace->modelIndex = 0;
		trace->partName = 0;
		trace->partGroup = 0;
		trace->boneIndex = 0xFE;
		trace->normal[0] = 0.0f;
		trace->normal[1] = 0.0f;
		trace->normal[2] = 0.0f;

		float delta[3];
		delta[0] = end[0] - start[0];
		delta[2] = end[2] - start[2];
		delta[1] = end[1] - start[1];
		const float deltaLengthSq = delta[2] * delta[2] + delta[0] * delta[0] + delta[1] * delta[1];
		if (deltaLengthSq == 0.0f)
			return;
		const DObjAnimMat* boneMatrix = obj->skel.mat;
		if (!boneMatrix)
			return;

		const float invL2 = 1.0f / deltaLengthSq;
		unsigned int lowestPriority = 2;
		const unsigned char* pos = reinterpret_cast<const unsigned char*>(reinterpret_cast<uintptr_t>(DupHeader(obj)) + 16);
		int hitT = -1;
		int traceHitT = -1;
		XModel** models = obj->models;
		const unsigned int numModels = obj->numModels;
		const unsigned char* modelParents = reinterpret_cast<const unsigned char*>(&models[numModels]);
		const unsigned int allModels = (1u << (numModels & 31)) - 1;
		unsigned int collisionDone = obj->ignoreCollision;
		unsigned int globalBoneIndex = 0;
		float hitSign = 0.0f;
		const DObjAnimMat* hitBoneMatrix = nullptr;
		const float solidHitFrac = trace->fraction;
		const unsigned int* hideHi = T4M::DObjExtOf(obj)->hide;
		unsigned short classificationArray[256];

		unsigned int modelBit = 1;
		for (unsigned int j = 0; j < numModels; ++j, modelBit <<= 1)
		{
			const XModel* model = models[j];
			const unsigned short* names = model->boneNames;
			const unsigned int size = static_cast<unsigned char>(model->numBones);
			collisionDone |= modelBit;
			const unsigned int ignoreCollision = modelBit & obj->ignoreCollision;
			if (ignoreCollision && collisionDone == allModels)
				break;

			for (unsigned int localBoneIndex = 0; localBoneIndex < size; ++localBoneIndex, ++globalBoneIndex, ++boneMatrix)
			{
				unsigned short classification = static_cast<unsigned char>(model->partClassification[localBoneIndex]);
				unsigned int currentPriority = priorityMap[classification];
				if (static_cast<int>(globalBoneIndex) == *pos - 1)
				{
					pos += 2;
					if (currentPriority == 1)
					{
						classification = classificationArray[pos[-1] - 1];
						currentPriority = priorityMap[classification];
					}
				}
				else if (currentPriority == 1)
				{
					const unsigned int numRootBones = static_cast<unsigned char>(model->numRootBones);
					if (localBoneIndex < numRootBones)
					{
						const unsigned char parentIndex = modelParents[j];
						classification = parentIndex == 0xFF ? 0 : classificationArray[parentIndex];
					}
					else
					{
						const unsigned int parent = static_cast<unsigned char>(model->parentList[localBoneIndex - numRootBones]);
						classification = classificationArray[globalBoneIndex - parent];
					}
					currentPriority = priorityMap[classification];
				}
				classificationArray[globalBoneIndex] = classification;
				if (ignoreCollision)
					continue;

				const XBoneInfo* boneInfo = &model->boneInfo[localBoneIndex];
				if (!*reinterpret_cast<const int*>(&boneInfo->radiusSquared))
					continue;
				const float radiusSquared = boneInfo->radiusSquared;
				if (4.0f > radiusSquared)
					continue;
				if (T4M::MaskTest(obj->hidePartBits, hideHi, globalBoneIndex))
					continue;
				if (lowestPriority > currentPriority)
					continue;

				float center[3];
				MatrixTransformVectorQuatTrans(boneInfo->offset, boneMatrix, center);
				const float startOffset2 = start[2] - center[2];
				const float startOffset1 = start[1] - center[1];
				const float startOffset0 = start[0] - center[0];
				const float dot = startOffset2 * delta[2] + startOffset1 * delta[1] + startOffset0 * delta[0];
				const float sphereFraction = -0.0f - dot * invL2;
				const float clampHigh = !(sphereFraction - 1.0f >= 0.0f) ? sphereFraction : 1.0f;
				const float capped = !(-0.0f - sphereFraction >= 0.0f) ? clampHigh : 0.0f;
				const float offset0 = delta[0] * capped + startOffset0;
				const float offset2 = delta[2] * capped + startOffset2;
				const float offset1 = delta[1] * capped + startOffset1;
				const float d2 = offset2 * offset2 + offset1 * offset1 + offset0 * offset0;
				const float diff2 = radiusSquared - d2;
				if (0.0f >= diff2)
					continue;
				if (lowestPriority == currentPriority && sphereFraction - sqrtf(diff2 * invL2) >= trace->fraction)
					continue;

				float localStart[3];
				float localEnd[3];
				InvMatrixTransformVectorQuatTrans(start, boneMatrix, localStart);
				InvMatrixTransformVectorQuatTrans(end, boneMatrix, localEnd);
				float enterFrac = 0.0f;
				float leaveFrac = lowestPriority == currentPriority ? trace->fraction : solidHitFrac;
				bool bStartSolid = true;
				bool bEndSolid = true;
				bool rejected = false;
				float sign = -1.0f;
				const float* bounds = boneInfo->bounds[0];
				for (;;)
				{
					for (int t = 0; t < 3; ++t)
					{
						const float dist1 = (localStart[t] - bounds[t]) * sign;
						const float dist2 = (localEnd[t] - bounds[t]) * sign;
						if (dist1 > 0.0f)
						{
							if (dist2 > 0.0f)
							{
								rejected = true;
								break;
							}
							const float dist = dist1 - dist2;
							bStartSolid = false;
							if (dist1 > dist * enterFrac)
							{
								enterFrac = dist1 / dist;
								if (enterFrac >= leaveFrac)
								{
									rejected = true;
									break;
								}
								hitSign = sign;
								hitT = t;
							}
						}
						else if (dist2 > 0.0f)
						{
							const float dist = dist1 - dist2;
							bEndSolid = false;
							if (dist1 > dist * leaveFrac)
							{
								leaveFrac = dist1 / dist;
								if (enterFrac >= leaveFrac)
								{
									rejected = true;
									break;
								}
							}
						}
					}
					if (rejected || sign == 1.0f)
						break;
					sign = 1.0f;
					bounds += 3;
				}
				if (rejected)
					continue;

				if (bStartSolid)
				{
					if (!bEndSolid)
						continue;
					if (start[1] * delta[1] + start[0] * delta[0] >= 0.0f)
						continue;
					trace->fraction = 0.0f;
					trace->modelIndex = static_cast<unsigned short>(j);
					trace->partName = names[localBoneIndex];
					trace->partGroup = classification;
					trace->boneIndex = static_cast<int>(localBoneIndex);
					Vec2NormalizeTo(start, trace->normal);
					return;
				}
				if (lowestPriority == currentPriority)
				{
					if (enterFrac >= trace->fraction)
						continue;
				}
				else
				{
					lowestPriority = currentPriority;
				}
				trace->fraction = enterFrac;
				trace->modelIndex = static_cast<unsigned short>(j);
				trace->boneIndex = static_cast<int>(localBoneIndex);
				trace->partName = names[localBoneIndex];
				trace->partGroup = classification;
				traceHitT = hitT;
				hitBoneMatrix = boneMatrix;
			}
		}

		if (!hitBoneMatrix)
			return;
		const float* q = hitBoneMatrix->quat;
		const float tw = hitBoneMatrix->transWeight;
		const float s0 = q[0] * tw;
		const float s1 = q[1] * tw;
		const float s2 = q[2] * tw;
		const float xx = q[0] * s0;
		const float xy = q[1] * s0;
		const float xz = q[2] * s0;
		const float xw = q[3] * s0;
		const float yy = q[1] * s1;
		const float yz = q[2] * s1;
		const float yw = q[3] * s1;
		const float zz = q[2] * s2;
		const float zw = q[3] * s2;
		float axis[3][3];
		axis[0][0] = 1.0f - (zz + yy);
		axis[0][1] = zw + xy;
		axis[0][2] = xz - yw;
		axis[1][0] = xy - zw;
		axis[1][1] = 1.0f - (zz + xx);
		axis[1][2] = yz + xw;
		axis[2][0] = yw + xz;
		axis[2][1] = yz - xw;
		axis[2][2] = 1.0f - (yy + xx);
		trace->normal[0] = axis[traceHitT][0] * hitSign;
		trace->normal[1] = axis[traceHitT][1] * hitSign;
		trace->normal[2] = axis[traceHitT][2] * hitSign;
	}

	// sub_619270 XModelTraceLineAnimated, run above 128 bones only: hidden bones 128+ from DObjExt
	// (vanilla reads a 4-word copy of hidePartBits). Float operations in the vanilla order.
	int XModelTraceLineAnimated256(const DObj_s* obj, unsigned int modelIndex, int baseBoneIndex, trace_t* results,
		const DObjAnimMat* boneMtxList, const float* localStart, const float* localEnd, int contentmask)
	{
		const XModel* model = obj->models[modelIndex];
		TraceExtents boneExtents = {};
		if (model->collLod < 0)
			return -1;
		const unsigned int* hideHi = T4M::DObjExtOf(obj)->hide;
		int partIndex = -1;
		const DObjAnimMat* baseMatList = model->baseMat;
		for (unsigned int i = 0; i < static_cast<unsigned int>(model->numCollSurfs); ++i)
		{
			const XModelCollSurf_s* csurf = &model->collSurfs[i];
			if (!(csurf->contents & contentmask))
				continue;
			const int boneIdx = csurf->boneIdx;
			if (T4M::MaskTest(obj->hidePartBits, hideHi, boneIdx + baseBoneIndex))
				continue;

			const DObjAnimMat* boneMtx = &boneMtxList[boneIdx];
			const DObjAnimMat* baseMat = &baseMatList[boneIdx];
			float end0;
			float end1;
			float end2;
			if (boneMtx->quat[0] == baseMat->quat[0] && boneMtx->quat[1] == baseMat->quat[1]
				&& boneMtx->quat[2] == baseMat->quat[2] && boneMtx->quat[3] == baseMat->quat[3]
				&& boneMtx->trans[0] == baseMat->trans[0] && boneMtx->trans[1] == baseMat->trans[1]
				&& boneMtx->trans[2] == baseMat->trans[2])
			{
				boneExtents.start[0] = localStart[0];
				boneExtents.start[1] = localStart[1];
				boneExtents.start[2] = localStart[2];
				end0 = localEnd[0];
				end1 = localEnd[1];
				end2 = localEnd[2];
			}
			else
			{
				float a[4][3];
				float m[4][3];
				ConvertQuatToInverseMat(baseMat, a);
				ConvertQuatToMat(boneMtx, m);
				const float* trans = boneMtx->trans;
				const float a00 = m[2][0] * a[0][2] + m[1][0] * a[0][1] + m[0][0] * a[0][0];
				const float a10 = a[1][2] * m[2][0] + a[1][1] * m[1][0] + a[1][0] * m[0][0];
				const float a20 = a[2][2] * m[2][0] + a[2][1] * m[1][0] + a[2][0] * m[0][0];
				const float a01 = m[2][1] * a[0][2] + m[1][1] * a[0][1] + m[0][1] * a[0][0];
				const float a11 = m[2][1] * a[1][2] + m[1][1] * a[1][1] + m[0][1] * a[1][0];
				const float a21 = m[2][1] * a[2][2] + m[1][1] * a[2][1] + m[0][1] * a[2][0];
				const float a12 = m[2][2] * a[1][2] + m[1][2] * a[1][1] + m[0][2] * a[1][0];
				const float a02 = m[2][2] * a[0][2] + m[1][2] * a[0][1] + m[0][2] * a[0][0];
				const float a22 = m[2][2] * a[2][2] + m[1][2] * a[2][1] + m[0][2] * a[2][0];
				const float a30 = a[3][2] * m[2][0] + a[3][1] * m[1][0] + a[3][0] * m[0][0] + trans[0];
				const float a31 = a[3][2] * m[2][1] + a[3][1] * m[1][1] + a[3][0] * m[0][1] + trans[1];
				const float a32 = a[3][2] * m[2][2] + a[3][1] * m[1][2] + a[3][0] * m[0][2] + trans[2];

				const float ls0 = localStart[0] - a30;
				const float ls1 = localStart[1] - a31;
				const float ls2 = localStart[2] - a32;
				const float le0 = localEnd[0] - a30;
				const float le2 = localEnd[2] - a32;
				const float le1 = localEnd[1] - a31;
				boneExtents.start[0] = ls2 * a02 + ls1 * a01 + ls0 * a00;
				boneExtents.start[1] = ls2 * a12 + ls1 * a11 + a10 * ls0;
				boneExtents.start[2] = ls2 * a22 + ls1 * a21 + a20 * ls0;
				end0 = le2 * a02 + le1 * a01 + le0 * a00;
				end1 = le2 * a12 + le1 * a11 + a10 * le0;
				end2 = le2 * a22 + le1 * a21 + a20 * le0;
			}

			// Inlined CM_CalcTraceExtents.
			boneExtents.end[0] = end0;
			boneExtents.end[1] = end1;
			boneExtents.end[2] = end2;
			for (int k = 0; k < 3; ++k)
			{
				const float d = boneExtents.start[k] - boneExtents.end[k];
				boneExtents.invDelta[k] = d == 0.0f ? 0.0f : 1.0f / d;
			}
			if (CM_TraceBox(&boneExtents, csurf->mins, csurf->maxs, results->fraction))
				continue;

			const float s0 = boneExtents.start[0];
			const float s1 = boneExtents.start[1];
			const float s2 = boneExtents.start[2];
			const float delta0 = end0 - s0;
			const float delta1 = end1 - s1;
			const float delta2 = end2 - s2;
			for (int j = 0; j < csurf->numCollTris; ++j)
			{
				const XModelCollTri_s* ctri = &csurf->collTris[j];
				const float endDist = ctri->plane[2] * end2 + ctri->plane[1] * end1 + ctri->plane[0] * end0 - ctri->plane[3];
				if (endDist >= 0.0f)
					continue;
				const float startDist = ctri->plane[1] * s1 + ctri->plane[2] * s2 + ctri->plane[0] * s0 - ctri->plane[3];
				if (0.0f >= startDist)
					continue;
				float frac = (startDist - 0.125f) / (startDist - endDist);
				if (!(frac >= 0.0f))
					frac = 0.0f;
				if (frac >= results->fraction)
					continue;
				const float hitFrac = startDist / (startDist - endDist);
				const float hit0 = delta0 * hitFrac + s0;
				const float hit1 = delta1 * hitFrac + s1;
				const float hit2 = delta2 * hitFrac + s2;
				const float s = ctri->svec[2] * hit2 + ctri->svec[1] * hit1 + ctri->svec[0] * hit0 - ctri->svec[3];
				if (-0.001f > s || s > 1.001f)
					continue;
				const float t = ctri->tvec[2] * hit2 + ctri->tvec[1] * hit1 + ctri->tvec[0] * hit0 - ctri->tvec[3];
				if (-0.001f > t || t + s > 1.001f)
					continue;
				partIndex = csurf->boneIdx;
				results->startsolid = false;
				results->allsolid = false;
				results->fraction = frac;
				results->surfaceFlags = csurf->surfFlags;
				results->contents = csurf->contents;
				results->normal[0] = ctri->plane[0];
				results->normal[1] = ctri->plane[1];
				results->normal[2] = ctri->plane[2];
			}
		}
		return partIndex;
	}

	// sub_60A590 DObjGeomTraceline, run above 128 bones only.
	void DObjGeomTraceline256(DObjTrace_s* results, const DObj_s* obj, const float* localStart, const float* localEnd, int contentmask)
	{
		results->modelIndex = 0;
		results->partName = 0;
		results->partGroup = 0;
		results->boneIndex = 0xFE;
		trace_t trace = {};
		trace.fraction = results->fraction;
		const DObjAnimMat* boneMtxList = obj->skel.mat;
		if (boneMtxList)
		{
			XModel** models = obj->models;
			const unsigned int numModels = obj->numModels;
			int boneIndex = 0;
			for (unsigned int i = 0; i < numModels; ++i)
			{
				const XModel* model = models[i];
				const int partIndex = XModelTraceLineAnimated256(obj, i, boneIndex, &trace, boneMtxList, localStart, localEnd, contentmask);
				if (partIndex >= 0)
				{
					results->modelIndex = static_cast<unsigned short>(i);
					results->partName = model->boneNames[partIndex];
					results->boneIndex = partIndex;
				}
				const int numBones = static_cast<unsigned char>(model->numBones);
				boneIndex += numBones;
				boneMtxList += numBones;
			}
		}
		results->fraction = trace.fraction;
		results->surfaceflags = trace.surfaceFlags;
		results->normal[0] = trace.normal[0];
		results->normal[1] = trace.normal[1];
		results->normal[2] = trace.normal[2];
	}

	inline DObj_s* ServerDObj(const gentity_s* ent)
	{
		const unsigned short slot = serverObjMap[ent->s.number];
		return slot ? reinterpret_cast<DObj_s*>(objBuf.get() + static_cast<short>(slot) * sizeof(DObj_s)) : nullptr;
	}
}

namespace T4_Reconstructed
{
	// @modified — sub_609A00 DObjTracelinePartBits ; vanilla callers hold int[4]: bones 128+ are not returned
	// (the pose call that follows computes all of them for such a DObj).
	extern "C" void __cdecl DObjTracelinePartBits(const DObj_s* obj, int* partBits)
	{
		int wide[8];
		TracelinePartBits8(obj, wide);
		memcpy(partBits, wide, 16);
	}

	// @modified — sub_60A6A0 DObjGeomTracelinePartBits ; same contract as DObjTracelinePartBits.
	extern "C" void __cdecl DObjGeomTracelinePartBits(const DObj_s* obj, int contentmask, int* partBits)
	{
		int wide[8];
		GeomTracelinePartBits8(obj, contentmask, wide);
		memcpy(partBits, wide, 16);
	}

	// @modified — sub_54DE20 G_DObjCalcPose ; callers hold int[4]: above 128 bones every bone 128+ is added,
	// with its ancestors below 128 (vanilla relies on a complete mask from the caller; the client path
	// completes it in CG_DObjCalcPose).
	extern "C" void __cdecl G_DObjCalcPose(const gentity_s* ent, int* partBits)
	{
		DObj_s* obj = ServerDObj(ent);
		int wide[8];
		if (obj && T4M::DObjMaskWords(obj) == 8)
		{
			T4M::DObjWidenPartBits(obj, partBits, wide);
			T4_Reconstructed::DObjCompleteHierarchyBits(obj, wide);
			partBits = wide;
		}
		if (T4M::SV_DObjCreateSkelForBones_BoneLimit(obj, partBits))
			return;
		const auto controller = entityHandlers[ent->handler].controller;
		if (controller)
			controller(ent, partBits);
		T4_Reconstructed::DObjCalcSkel(obj, partBits);
	}
}

namespace T4M
{
	// @wrapper — sub_609C20 DObjTraceline: vanilla at 128 bones or less, DObjTraceline256 above.
	extern "C" void __cdecl DObjTraceline_BoneLimit(DObj_s* obj, const float* start, const float* end,
		const unsigned char* priorityMap, DObjTrace_s* trace)
	{
		if (DObjMaskWords(obj) == 8)
		{
			DObjTraceline256(obj, start, end, priorityMap, trace);
			return;
		}
		using Fn = void(__cdecl*)(DObj_s*, const float*, const float*, const unsigned char*, DObjTrace_s*);
		reinterpret_cast<Fn>(s_dobjTraceline)(obj, start, end, priorityMap, trace);
	}

	// @wrapper — sub_60A590 DObjGeomTraceline above 128 bones (W_DObjGeomTraceline keeps vanilla below).
	extern "C" void __cdecl DObjGeomTraceline_BoneLimit(DObjTrace_s* results, const DObj_s* obj, const float* localStart,
		const float* localEnd, int contentmask)
	{
		DObjGeomTraceline256(results, obj, localStart, localEnd, contentmask);
	}

	// @modified — sub_5A9940 SV_XModelDebugBoxes (g_debugLocDamage) ; nothing drawn above 128 bones
	// (vanilla boneInfoArray[128] on the stack ; CoD4 asserts numBones <= 128 here).
	extern "C" void __cdecl SV_XModelDebugBoxes_BoneLimit(gentity_s* ent)
	{
		const DObj_s* obj = ServerDObj(ent);
		if (obj && DObjMaskWords(obj) == 8)
			return;
		reinterpret_cast<void(__cdecl*)(gentity_s*)>(s_xmodelDebugBoxes)(ent);
	}
}

// @wrapper — usercall(obj@edx, partBits) -> cdecl. Detoured over sub_609A00.
__declspec(naked) void W_DObjTracelinePartBits()
{
	__asm
	{
		push dword ptr [esp + 4]
		push edx
		call T4_Reconstructed::DObjTracelinePartBits
		add  esp, 8
		ret
	}
}

// Trampolines of sub_54DE20 / sub_54DE80: DObjs of 128 bones or less keep the vanilla pose code.
static uintptr_t s_gDObjCalcPose;
static uintptr_t s_gDObjCalcBone;

// @new — bones of the server DObj of ent (0 when it has none).
static int __cdecl BoneLimit_ServerDObjBones(const gentity_s* ent)
{
	const unsigned short slot = serverObjMap[ent->s.number];
	if (!slot)
		return 0;
	return reinterpret_cast<const DObj_s*>(objBuf.get() + static_cast<short>(slot) * sizeof(DObj_s))->numBones;
}

// ── `bonelimit_ab` (@new): reconstruction then vanilla on the same DObj state (128 bones or less), first
//    difference printed, the vanilla result kept. Hunts the reconstruction defect that left turrets unmanned.
static bool s_poseAB;
static int  s_poseABCalls;
static int  s_poseABDiffs;

namespace
{
	struct PoseSnap
	{
		DSkel       skel;
		DObjAnimMat mat[128];
	};

	DObj_s* AB_ServerDObj(const gentity_s* ent)
	{
		const unsigned short slot = serverObjMap[ent->s.number];
		return slot ? reinterpret_cast<DObj_s*>(objBuf.get() + static_cast<short>(slot) * sizeof(DObj_s)) : nullptr;
	}

	void AB_Snap(const DObj_s* obj, PoseSnap* s)
	{
		s->skel = obj->skel;
		if (obj->skel.mat)
			memcpy(s->mat, obj->skel.mat, obj->numBones * sizeof(DObjAnimMat));
	}

	// Matrices are written back only when the first call kept this frame's buffer (an older one may belong
	// to another DObj by now).
	void AB_Restore(DObj_s* obj, const PoseSnap* pre, const PoseSnap* after)
	{
		obj->skel = pre->skel;
		if (pre->skel.mat && pre->skel.mat == after->skel.mat && pre->skel.timeStamp == after->skel.timeStamp)
			memcpy(pre->skel.mat, pre->mat, obj->numBones * sizeof(DObjAnimMat));
	}

	void AB_Compare(const char* what, const gentity_s* ent, const DObj_s* obj, int arg, const PoseSnap* rec, const PoseSnap* van)
	{
		++s_poseABCalls;
		static const char* const kMask[3] = { "anim", "control", "skel" };
		const unsigned int* r = reinterpret_cast<const unsigned int*>(&rec->skel.partBits);
		const unsigned int* v = reinterpret_cast<const unsigned int*>(&van->skel.partBits);
		for (int w = 0; w < 12; ++w)
		{
			if (r[w] == v[w])
				continue;
			if (s_poseABDiffs++ < 40)
				Com_Printf(0, "[T4M][ab] %s ent %d (%s, %d bones) arg %d: %s[%d] recon %08X vanilla %08X\n", what,
					ent->s.number, obj->models[0]->name, obj->numBones, arg, kMask[w / 4], w % 4, r[w], v[w]);
			return;
		}
		if (!rec->skel.mat || !van->skel.mat)
			return;
		for (int b = 0; b < obj->numBones; ++b)
		{
			if (!(v[8 + (b >> 5)] & (0x80000000u >> (b & 31))) || !memcmp(&rec->mat[b], &van->mat[b], sizeof(DObjAnimMat)))
				continue;
			if (s_poseABDiffs++ < 40)
			{
				const DObjAnimMat& a = rec->mat[b];
				const DObjAnimMat& c = van->mat[b];
				Com_Printf(0, "[T4M][ab] %s ent %d (%s, %d bones) arg %d: bone %d recon q(%g %g %g %g) t(%g %g %g) "
					"vanilla q(%g %g %g %g) t(%g %g %g)\n", what, ent->s.number, obj->models[0]->name, obj->numBones, arg, b,
					a.quat[0], a.quat[1], a.quat[2], a.quat[3], a.trans[0], a.trans[1], a.trans[2],
					c.quat[0], c.quat[1], c.quat[2], c.quat[3], c.trans[0], c.trans[1], c.trans[2]);
			}
			return;
		}
	}
}

static void __cdecl BoneLimit_PoseAB_Pose(const gentity_s* ent, int* partBits)
{
	const uintptr_t fn = s_gDObjCalcPose;
	DObj_s* obj = AB_ServerDObj(ent);
	if (obj)
	{
		PoseSnap pre, rec, van;
		int recBits[4];
		memcpy(recBits, partBits, sizeof(recBits));
		AB_Snap(obj, &pre);
		T4_Reconstructed::G_DObjCalcPose(ent, recBits);
		AB_Snap(obj, &rec);
		AB_Restore(obj, &pre, &rec);
		__asm { push partBits }
		__asm { mov  edi, ent }
		__asm { call fn }
		__asm { add  esp, 4 }
		AB_Snap(obj, &van);
		AB_Compare("G_DObjCalcPose", ent, obj, partBits[0], &rec, &van);
		return;
	}
	__asm { push partBits }
	__asm { mov  edi, ent }
	__asm { call fn }
	__asm { add  esp, 4 }
}

static void __cdecl BoneLimit_PoseAB_Bone(const gentity_s* ent, int boneIndex)
{
	const uintptr_t fn = s_gDObjCalcBone;
	DObj_s* obj = AB_ServerDObj(ent);
	if (obj)
	{
		PoseSnap pre, rec, van;
		AB_Snap(obj, &pre);
		T4_Reconstructed::G_DObjCalcBone(ent, boneIndex);
		AB_Snap(obj, &rec);
		AB_Restore(obj, &pre, &rec);
		__asm { push boneIndex }
		__asm { mov  edi, ent }
		__asm { call fn }
		__asm { add  esp, 4 }
		AB_Snap(obj, &van);
		AB_Compare("G_DObjCalcBone", ent, obj, boneIndex, &rec, &van);
		return;
	}
	__asm { push boneIndex }
	__asm { mov  edi, ent }
	__asm { call fn }
	__asm { add  esp, 4 }
}

namespace T4M
{
	// @new — `bonelimit_ab`
	void BoneLimit_PoseAB_f()
	{
		s_poseAB = !s_poseAB;
		if (s_poseAB)
		{
			s_poseABCalls = s_poseABDiffs = 0;
			Com_Printf(0, "[T4M][ab] on: server pose, reconstruction vs vanilla (128 bones or less)\n");
		}
		else
			Com_Printf(0, "[T4M][ab] off: %d calls compared, %d differences\n", s_poseABCalls, s_poseABDiffs);
	}
}

// @wrapper — usercall(ent@edi, partBits): vanilla up to 128 bones, reconstruction above. Hooked over sub_54DE20.
__declspec(naked) void W_G_DObjCalcPose()
{
	__asm
	{
		push edi
		call BoneLimit_ServerDObjBones
		add  esp, 4
		cmp  eax, 128
		jbe  vanilla
		push dword ptr [esp + 4]
		push edi
		call T4_Reconstructed::G_DObjCalcPose
		add  esp, 8
		ret
	vanilla:
		cmp  byte ptr [s_poseAB], 0
		je   plain
		push dword ptr [esp + 4]
		push edi
		call BoneLimit_PoseAB_Pose
		add  esp, 8
		ret
	plain:
		jmp  dword ptr [s_gDObjCalcPose]
	}
}

// @wrapper — usercall(results@edi, obj, localStart, localEnd, contentmask): vanilla at 128 bones or less.
// Hooked over sub_60A590.
__declspec(naked) void W_DObjGeomTraceline()
{
	__asm
	{
		mov  eax, dword ptr [esp + 4]
		cmp  byte ptr [eax + 0Ah], 80h
		ja   above128
		jmp  dword ptr [s_dobjGeomTraceline]
	above128:
		push dword ptr [esp + 10h]
		push dword ptr [esp + 10h]
		push dword ptr [esp + 10h]
		push dword ptr [esp + 10h]
		push edi
		call T4M::DObjGeomTraceline_BoneLimit
		add  esp, 14h
		ret
	}
}

// ── Skinning ─────────────────────────────────────────────────────────────────────────────
// R_SkinSceneDObjModels moves each surface's partBits to its model's bones through a 7-word window
// (bones 128+ lost) and queues R_SkinXModelCmd (worker command of fixed size, 4 words of bones), whose
// boneSkelMats[128] is on the stack. Above 128 bones both run reconstructed; the worker rebuilds the
// bone words 4-7 from the surfaces of the command.

static uintptr_t s_skinSceneDObjModels;
static uintptr_t s_skinXModelCmd;

namespace
{
	constexpr int SKIN_SURF_RIGID = -2;
	constexpr int SKIN_SURF_HIDDEN = -3;

	// partBits of an xmodel surface moved to the bones of its model in the DObj, over 8 words.
	void SurfacePartBits8(const XSurface* surface, int boneIndex, unsigned int* out)
	{
		for (int i = 0; i < 8; ++i)
			out[i] = 0;
		const int div = boneIndex >> 5;
		const int mod = boneIndex & 31;
		for (int k = 0; k < 4 && div + k < 8; ++k)
		{
			const unsigned int bits = surface->partBits[k];
			out[div + k] |= mod ? bits >> mod : bits;
			if (mod && div + k + 1 < 8)
				out[div + k + 1] |= bits << (32 - mod);
		}
	}

	// sub_71E040 R_SkinSceneDObjModels (CoD4 r_dobj_skin.cpp), run above 128 bones only.
	int SkinSceneDObjModels256(GfxSceneEntity* sceneEnt, const DObj_s* obj, const DObjAnimMat* boneMatrix)
	{
		alignas(16) unsigned char surfsBuffer[0x3800];
		SkinXModelCmd skinCmd = {};
		unsigned char* surfPos = surfsBuffer;
		unsigned int numSkinnedVerts = 0;
		const unsigned int numModels = obj->numModels;
		if (!numModels)
			return 0;

		unsigned int hidePartBits[8];
		memcpy(hidePartBits, obj->hidePartBits, 16);
		memcpy(hidePartBits + 4, T4M::DObjExtOf(obj)->hide, 16);

		unsigned int totalSurfaceCount = 0;
		int boneIndex = 0;
		for (unsigned int lod = 0; lod < numModels; ++lod)
		{
			const XModel* model = obj->models[lod];
			const int boneCount = static_cast<unsigned char>(model->numBones);
			const int cullLod = sceneEnt->cull.lods[lod];
			if (cullLod >= 0)
			{
				GfxModelSurfaceInfo targ = {};
				targ.baseMat = model->baseMat;
				targ.boneIndex = static_cast<char>(boneIndex);
				targ.boneCount = static_cast<char>(boneCount);
				targ.gfxEntIndex = sceneEnt->gfxEntIndex;
				targ.lightingHandle = 0;
				const XModelLodInfo& lodInfo = model->lodInfo[cullLod];
				const unsigned int surfaceCount = lodInfo.numsurfs;
				totalSurfaceCount += surfaceCount;
				XSurface* surfaces = &model->surfs[lodInfo.surfIndex];
				for (unsigned int i = 0; i < surfaceCount; ++i)
				{
					XSurface* surface = &surfaces[i];
					unsigned int partBitsCheck[8];
					SurfacePartBits8(surface, boneIndex, partBitsCheck);
					unsigned int hidden = 0;
					for (int k = 0; k < 8; ++k)
						hidden |= partBitsCheck[k] & hidePartBits[k];
					if (hidden)
					{
						*reinterpret_cast<int*>(surfPos) = SKIN_SURF_HIDDEN;
						surfPos += 4;
						continue;
					}
					for (int k = 0; k < 4; ++k)
						skinCmd.surfacePartBits[k] |= partBitsCheck[k];
					GfxModelSkinnedSurface* rec = reinterpret_cast<GfxModelSkinnedSurface*>(surfPos);
					const int surfBufSize = R_PreSkinXSurface(obj, surface, &targ, &numSkinnedVerts, rec);
					rec->info = targ;
					rec->xsurf = surface;
					surfPos += surfBufSize;
				}
			}
			boneIndex += boneCount;
		}

		BYTE* fe = *frontEndDataOut;
		if (numSkinnedVerts)
		{
			if (*gfxBuf_skinCache)
			{
				const int skinnedCachedOffset = R_AllocSkinnedCachedVerts(numSkinnedVerts);
				if (skinnedCachedOffset < 0)
					return 0;
				int oldSkinnedCachedOffset = static_cast<int>(0x80000001);
				if (*gfxBuf_fastSkin)
				{
					GfxSkinCacheEntry* entry = reinterpret_cast<GfxSkinCacheEntry*>(reinterpret_cast<BYTE*>(sceneEnt->pose) + 0x3C);
					if (entry->ageCount < 3 && *gfxBuf_skinnedCacheNormalsFrameCount - entry->frameCount == 1
						&& entry->numSkinnedVerts == numSkinnedVerts)
					{
						oldSkinnedCachedOffset = entry->skinnedCachedOffset;
						++entry->ageCount;
					}
					else
					{
						entry->ageCount = 0;
					}
					entry->frameCount = *gfxBuf_skinnedCacheNormalsFrameCount;
					entry->numSkinnedVerts = static_cast<unsigned short>(numSkinnedVerts);
					entry->skinnedCachedOffset = skinnedCachedOffset;
				}
				unsigned char* p = surfsBuffer;
				for (unsigned int i = 0; i < totalSurfaceCount; ++i)
				{
					GfxModelSkinnedSurface* rec = reinterpret_cast<GfxModelSkinnedSurface*>(p);
					if (rec->skinnedCachedOffset == SKIN_SURF_RIGID)
						p += sizeof(GfxModelRigidSurface);
					else if (rec->skinnedCachedOffset == SKIN_SURF_HIDDEN)
						p += 4;
					else
					{
						const int size = rec->skinnedCachedOffset << 5;
						rec->u.oldSkinnedCachedOffset = oldSkinnedCachedOffset + size;
						rec->skinnedCachedOffset = size + skinnedCachedOffset;
						p += sizeof(GfxModelSkinnedSurface);
					}
				}
			}
			else
			{
				const unsigned int vertsSize = numSkinnedVerts << 5;
				const unsigned int firstSurf = _InterlockedExchangeAdd(reinterpret_cast<volatile long*>(fe + 0x144DA0), vertsSize);
				if (firstSurf + vertsSize > 0x600000)
				{
					R_WarnOncePerFrame(5);
					return 0;
				}
				BYTE* tempSkinBuf = *reinterpret_cast<BYTE**>(fe + 0x144D9C);
				const DWORD allocType = static_cast<int>(vertsSize) > 0x20000 ? MEM_COMMIT : MEM_COMMIT | MEM_TOP_DOWN;
				if (!VirtualAlloc(tempSkinBuf + firstSurf, vertsSize, allocType, PAGE_READWRITE))
					Sys_OutOfMemError("C:\\cod5\\cod\\codsrc\\src\\universal\\com_memory.cpp", 0x187);
				unsigned char* p = surfsBuffer;
				for (unsigned int i = 0; i < totalSurfaceCount; ++i)
				{
					GfxModelSkinnedSurface* rec = reinterpret_cast<GfxModelSkinnedSurface*>(p);
					if (rec->skinnedCachedOffset == SKIN_SURF_RIGID)
						p += sizeof(GfxModelRigidSurface);
					else if (rec->skinnedCachedOffset == SKIN_SURF_HIDDEN)
						p += 4;
					else
					{
						rec->u.oldSkinnedCachedOffset = static_cast<int>(reinterpret_cast<uintptr_t>(
							*reinterpret_cast<BYTE**>(fe + 0x144D9C) + (rec->skinnedCachedOffset << 5) + firstSurf));
						rec->skinnedCachedOffset = -1;
						p += sizeof(GfxModelSkinnedSurface);
					}
				}
			}
		}

		const unsigned int totalSurfSize = static_cast<unsigned int>(surfPos - surfsBuffer);
		const unsigned int startSurfPos = _InterlockedExchangeAdd(reinterpret_cast<volatile long*>(fe + 0x13B158), totalSurfSize);
		if (startSurfPos + totalSurfSize > 0x40000)
		{
			R_WarnOncePerFrame(7);
			return 0;
		}
		void* firstSurf = fe + startSurfPos;
		sceneEnt->skinnedSurfs = firstSurf;
		Sys_MemCpy(firstSurf, surfsBuffer, totalSurfSize);
		if (!numSkinnedVerts)
			return static_cast<int>(totalSurfaceCount);
		skinCmd.modelSurfs = firstSurf;
		skinCmd.mat = boneMatrix;
		skinCmd.surfCount = static_cast<unsigned short>(totalSurfaceCount);
		R_AddWorkerCmd(0x12, &skinCmd);
		return static_cast<int>(totalSurfaceCount);
	}

	// sub_747D90 R_SkinXModelCmd (CoD4 r_model_skin.cpp) for a command reaching bone 128:
	// boneSkelMats[DOBJ_MAX_BONES] (vanilla 128 on the stack), bone words 4-7 given by the caller.
	void SkinXModelCmd256(const SkinXModelCmd* cmd, const unsigned int* highBits)
	{
		alignas(16) DObjSkelMat boneSkelMats[T4M::DOBJ_MAX_BONES];
		unsigned int partBits[8];
		for (int i = 0; i < 4; ++i)
			partBits[i] = cmd->surfacePartBits[i];
		for (int i = 0; i < 4; ++i)
			partBits[4 + i] = highBits[i];

		const bool sseEnabled = (*sys_SSE)->current.boolean && (*r_sse_skinning)->current.boolean;
		const bool fastSkin = *gfxBuf_fastSkin;
		bool sseStateUsed = false;
		const DObjAnimMat* mat = cmd->mat;
		const unsigned char* surfPos = static_cast<const unsigned char*>(cmd->modelSurfs);
		int boneIndex = -1;
		for (unsigned int i = 0; i < cmd->surfCount; ++i)
		{
			const GfxModelSkinnedSurface* skinnedSurf = reinterpret_cast<const GfxModelSkinnedSurface*>(surfPos);
			if (skinnedSurf->skinnedCachedOffset == SKIN_SURF_HIDDEN)
			{
				surfPos += 4;
				continue;
			}
			const int surfBoneIndex = static_cast<unsigned char>(skinnedSurf->info.boneIndex);
			if (boneIndex != surfBoneIndex)
			{
				const int totalBones = surfBoneIndex + static_cast<unsigned char>(skinnedSurf->info.boneCount);
				const DObjAnimMat* baseMats = static_cast<const DObjAnimMat*>(skinnedSurf->info.baseMat) - surfBoneIndex;
				boneIndex = surfBoneIndex;
				for (int j = surfBoneIndex; j < totalBones; ++j)
				{
					if (!(partBits[j >> 5] & (0x80000000u >> (j & 31))))
						continue;
					if (sseStateUsed)
					{
						sseStateUsed = false;
						_mm_empty();
					}
					alignas(16) DObjSkelMat mat0;
					alignas(16) DObjSkelMat mat1;
					ConvertQuatToInverseSkelMat(&baseMats[j], &mat0);
					ConvertQuatToSkelMat(&mat[j], &mat1);
					R_MultiplySkelMat(&mat0, &mat1, &boneSkelMats[j]);
					boneSkelMats[j].axis[0][3] = 0.0f;
					boneSkelMats[j].axis[1][3] = 0.0f;
					boneSkelMats[j].axis[2][3] = 0.0f;
					boneSkelMats[j].origin[3] = 1.0f;
				}
			}
			if (skinnedSurf->skinnedCachedOffset == SKIN_SURF_RIGID)
			{
				surfPos += sizeof(GfxModelRigidSurface);
				continue;
			}
			surfPos += sizeof(GfxModelSkinnedSurface);

			const XSurface* xsurf = skinnedSurf->xsurf;
			const int cachedOffset = skinnedSurf->skinnedCachedOffset;
			void* skinnedVert = cachedOffset >= 0 ? static_cast<void*>(*gfxBuf_skinnedCacheLockAddr + cachedOffset)
				: static_cast<void*>(skinnedSurf->u.skinnedVert);
			const DObjSkelMat* boneMatrix = &boneSkelMats[boneIndex];
			if (sseEnabled)
			{
				if (!sseStateUsed)
				{
					sseStateUsed = true;
					_mm_empty();
				}
				void* normalOut = nullptr;
				void* normalIn = nullptr;
				if (fastSkin)
				{
					if (cachedOffset >= 0)
						normalOut = *gfxBuf_skinnedCacheNormalsAddr + (cachedOffset >> 5) * 8;
					const int oldOffset = skinnedSurf->u.oldSkinnedCachedOffset;
					if (oldOffset >= 0)
						normalIn = *gfxBuf_oldSkinnedCacheNormalsAddr + (oldOffset >> 5) * 8;
				}
				R_SkinXSurfaceSkinnedSse(xsurf, boneMatrix, normalIn, normalOut, skinnedVert);
			}
			else if (!xsurf->deformed)
			{
				R_SkinXSurfaceRigid(xsurf, boneMatrix, skinnedVert);
			}
			else
			{
				R_SkinXSurfaceWeight(xsurf->verts0, &xsurf->vertInfo, boneMatrix, skinnedVert);
			}
		}
		if (sseStateUsed)
			_mm_empty();
	}
}

namespace T4M
{
	// @wrapper — sub_71E040 R_SkinSceneDObjModels: vanilla at 128 bones or less, SkinSceneDObjModels256 above.
	extern "C" int __cdecl R_SkinSceneDObjModels_BoneLimit(GfxSceneEntity* sceneEnt, const DObj_s* obj, const DObjAnimMat* boneMatrix)
	{
		if (DObjMaskWords(obj) == 8)
			return SkinSceneDObjModels256(sceneEnt, obj, boneMatrix);
		using Fn = int(__cdecl*)(GfxSceneEntity*, const DObj_s*, const DObjAnimMat*);
		return reinterpret_cast<Fn>(s_skinSceneDObjModels)(sceneEnt, obj, boneMatrix);
	}

	// @wrapper — sub_747D90 R_SkinXModelCmd: vanilla while no surface of the command reaches bone 128.
	extern "C" void __cdecl R_SkinXModelCmd_BoneLimit(const SkinXModelCmd* cmd)
	{
		unsigned int highBits[4] = {};
		bool above128 = false;
		const unsigned char* surfPos = static_cast<const unsigned char*>(cmd->modelSurfs);
		for (unsigned int i = 0; i < cmd->surfCount; ++i)
		{
			const GfxModelSkinnedSurface* surf = reinterpret_cast<const GfxModelSkinnedSurface*>(surfPos);
			if (surf->skinnedCachedOffset == SKIN_SURF_HIDDEN)
			{
				surfPos += 4;
				continue;
			}
			const int boneIndex = static_cast<unsigned char>(surf->info.boneIndex);
			if (boneIndex + static_cast<unsigned char>(surf->info.boneCount) > 128)
			{
				above128 = true;
				unsigned int bits[8];
				SurfacePartBits8(surf->xsurf, boneIndex, bits);
				for (int k = 0; k < 4; ++k)
					highBits[k] |= bits[4 + k];
			}
			surfPos += surf->skinnedCachedOffset == SKIN_SURF_RIGID ? sizeof(GfxModelRigidSurface) : sizeof(GfxModelSkinnedSurface);
		}
		if (above128)
		{
			SkinXModelCmd256(cmd, highBits);
			return;
		}
		reinterpret_cast<void(__cdecl*)(const SkinXModelCmd*)>(s_skinXModelCmd)(cmd);
	}
}

// ── GSC hidepart / showpart / showallparts ───────────────────────────────────────────────
// Vanilla edits the server DObj's hidePartBits through a 4-word copy on the stack: the bit of a
// bone 128+ lands on the return address. Above 128 bones the words 4-7 live in DObjExt::hide.

static uintptr_t s_gscrHidePart;
static uintptr_t s_gscrShowPart;
static uintptr_t s_gscrShowAllParts;

namespace
{
	inline const char* SL_StrOrNull(unsigned int stringValue)
	{
		return stringValue ? SL_Str(stringValue) : nullptr;
	}

	// Server DObj of a script entity reference above 128 bones, else nullptr (vanilla handles it).
	DObj_s* ScriptEntDObj256(unsigned int entref)
	{
		if (entref >> 16)
			return nullptr;
		DObj_s* obj = ServerDObj(&g_entities[entref & 0xFFFF]);
		return obj && T4M::DObjMaskWords(obj) == 8 ? obj : nullptr;
	}

	// sub_518310 / sub_5184A0 GScr_HidePart / GScr_ShowPart (CoD4 g_scr_main.cpp) past the DObj lookup.
	void GScr_HideShowPart256(DObj_s* obj, bool hide)
	{
		unsigned char boneIndex = 0xFE;
		const unsigned int partName = Scr_GetConstLowercaseString(SCRIPTINSTANCE_SERVER, 0);
		if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) == 1)
		{
			if (!DObjGetBoneIndex(obj, partName, &boneIndex))
				Scr_Error(Com_FormatMsg("cannot find part '%s' in entity model", SL_StrOrNull(partName)), SCRIPTINSTANCE_SERVER, 0);
		}
		else
		{
			const char* modelName = SL_StrOrNull(Scr_GetConstString(SCRIPTINSTANCE_SERVER, 1));
			if (!DObjGetModelBoneIndex(obj, modelName, partName, &boneIndex))
				Scr_Error(Com_FormatMsg("cannot find part '%s' in entity model '%s'", SL_StrOrNull(partName), modelName),
					SCRIPTINSTANCE_SERVER, 0);
		}
		unsigned int* word = T4M::MaskWord(obj->hidePartBits, T4M::DObjExtOf(obj)->hide, boneIndex);
		const unsigned int bit = 0x80000000u >> (boneIndex & 31);
		if (hide)
			*word |= bit;
		else
			*word &= ~bit;
	}
}

namespace T4M
{
	// @wrapper — sub_518310 GScr_HidePart: vanilla at 128 bones or less.
	extern "C" void __cdecl GScr_HidePart_BoneLimit(unsigned int entref)
	{
		if (DObj_s* obj = ScriptEntDObj256(entref))
		{
			GScr_HideShowPart256(obj, true);
			return;
		}
		reinterpret_cast<void(__cdecl*)(unsigned int)>(s_gscrHidePart)(entref);
	}

	// @wrapper — sub_5184A0 GScr_ShowPart: vanilla at 128 bones or less.
	extern "C" void __cdecl GScr_ShowPart_BoneLimit(unsigned int entref)
	{
		if (DObj_s* obj = ScriptEntDObj256(entref))
		{
			GScr_HideShowPart256(obj, false);
			return;
		}
		reinterpret_cast<void(__cdecl*)(unsigned int)>(s_gscrShowPart)(entref);
	}

	// @wrapper — sub_518630 GScr_ShowAllParts, then the words 4-7.
	extern "C" void __cdecl GScr_ShowAllParts_BoneLimit(unsigned int entref)
	{
		reinterpret_cast<void(__cdecl*)(unsigned int)>(s_gscrShowAllParts)(entref);
		if (DObj_s* obj = ScriptEntDObj256(entref))
			memset(DObjExtOf(obj)->hide, 0, sizeof(DObjExtOf(obj)->hide));
	}
}

// @wrapper — usercall(outMat@esi, obj, boneIndex) -> cdecl. Detoured over sub_60A880.
__declspec(naked) void W_DObjGetBasePoseMatrix()
{
	__asm
	{
		push esi
		push dword ptr [esp + 0Ch]
		push dword ptr [esp + 0Ch]
		call T4_Reconstructed::DObjGetBasePoseMatrix
		add  esp, 0Ch
		ret
	}
}

// @wrapper — usercall(ent@edi, boneIndex): vanilla up to 128 bones, reconstruction above. Hooked over sub_54DE80.
__declspec(naked) void W_G_DObjCalcBone()
{
	__asm
	{
		push edi
		call BoneLimit_ServerDObjBones
		add  esp, 4
		cmp  eax, 128
		jbe  vanilla
		push dword ptr [esp + 4]
		push edi
		call T4_Reconstructed::G_DObjCalcBone
		add  esp, 8
		ret
	vanilla:
		cmp  byte ptr [s_poseAB], 0
		je   plain
		push dword ptr [esp + 4]
		push edi
		call BoneLimit_PoseAB_Bone
		add  esp, 8
		ret
	plain:
		jmp  dword ptr [s_gDObjCalcBone]
	}
}

// @wrapper — usercall(obj@esi, boneIndex@ecx, partBits) -> cdecl. Detoured over sub_60BEF0.
__declspec(naked) void W_DObjSetRotTransIndex()
{
	__asm
	{
		push ecx
		push dword ptr [esp + 8]
		push esi
		call T4_Reconstructed::DObjSetRotTransIndex
		add  esp, 0Ch
		ret
	}
}

// @wrapper — usercall(boneIndex@eax, obj, partBits, angles) -> cdecl. Detoured over sub_60BF30.
__declspec(naked) void W_DObjSetControlTagAngles()
{
	__asm
	{
		push dword ptr [esp + 0Ch]
		push eax
		push dword ptr [esp + 10h]
		push dword ptr [esp + 10h]
		call T4_Reconstructed::DObjSetControlTagAngles
		add  esp, 10h
		ret
	}
}

// @wrapper — usercall(boneIndex@ecx, angles@eax, obj, partBits, trans) -> cdecl. Detoured over sub_60C050.
__declspec(naked) void W_DObjSetLocalTag()
{
	__asm
	{
		push eax
		push dword ptr [esp + 10h]
		push ecx
		push dword ptr [esp + 14h]
		push dword ptr [esp + 14h]
		call T4_Reconstructed::DObjSetLocalTag
		add  esp, 14h
		ret
	}
}

// @wrapper — usercall(obj@eax, partBits@edx, lods) -> cdecl ; edx is preserved for the callers.
__declspec(naked) void W_DObjGetSurfaces()
{
	__asm
	{
		push edx
		push dword ptr [esp + 8]
		push edx
		push eax
		call T4_Reconstructed::DObjGetSurfaces
		add  esp, 0Ch
		pop  edx
		ret
	}
}

// @wrapper — usercall(obj@esi, hidePartBits@edi, pose, pMat) -> cdecl. Detoured over sub_6D3C20.
__declspec(naked) void W_R_MarkUtil_GetDObjAnimMatAndHideParts()
{
	__asm
	{
		push dword ptr [esp + 8]
		push dword ptr [esp + 8]
		push edi
		push esi
		call T4_Reconstructed::R_MarkUtil_GetDObjAnimMatAndHideParts
		add  esp, 10h
		ret
	}
}

// @wrapper — usercall(markInfo@eax) -> cdecl. Detoured over sub_6D3C80.
__declspec(naked) void W_R_MarkFragments_SceneDObjs()
{
	__asm
	{
		push eax
		call T4_Reconstructed::R_MarkFragments_SceneDObjs
		add  esp, 4
		ret
	}
}

// @wrapper — usercall(pLocalSceneEnt@edx, sceneEnt, pObj, waitForCullState) -> cdecl. Detoured over sub_72F0B0.
__declspec(naked) void W_R_UpdateSceneEntBounds()
{
	__asm
	{
		push dword ptr [esp + 0Ch]
		push dword ptr [esp + 0Ch]
		push edx
		push dword ptr [esp + 10h]
		call T4_Reconstructed::R_UpdateSceneEntBounds
		add  esp, 10h
		ret
	}
}

// @wrapper — usercall(obj@esi, partBits, pMatOut) -> cdecl. Hooked over sub_478B80.
__declspec(naked) void W_CL_DObjCreateSkelForBones()
{
	__asm
	{
		push dword ptr [esp + 8]
		push dword ptr [esp + 8]
		push esi
		call T4M::CL_DObjCreateSkelForBones_BoneLimit
		add  esp, 0Ch
		ret
	}
}

// @wrapper — usercall(obj@eax, partBits@edx) -> cdecl. Hooked over sub_5A97F0.
__declspec(naked) void W_SV_DObjCreateSkelForBones()
{
	__asm
	{
		push edx
		push eax
		call T4M::SV_DObjCreateSkelForBones_BoneLimit
		add  esp, 8
		ret
	}
}

// @wrapper — usercall(obj@esi, boneIndex@edx) -> cdecl. Hooked over sub_63B380.
__declspec(naked) void W_CL_DObjCreateSkelForBone()
{
	__asm
	{
		push edx
		push esi
		call T4M::CL_DObjCreateSkelForBone_BoneLimit
		add  esp, 8
		ret
	}
}

// @wrapper — usercall(obj@esi, boneIndex@edx) -> cdecl. Hooked over sub_5A9790.
__declspec(naked) void W_SV_DObjCreateSkelForBone()
{
	__asm
	{
		push edx
		push esi
		call T4M::SV_DObjCreateSkelForBone_BoneLimit
		add  esp, 8
		ret
	}
}

// @wrapper — usercall(obj@esi, partBits) -> cdecl. Detoured over sub_613AE0.
__declspec(naked) void W_DObjCalcAnim()
{
	__asm
	{
		push dword ptr [esp + 4]
		push esi
		call T4_Reconstructed::DObjCalcAnim
		add  esp, 8
		ret
	}
}

// @wrapper — usercall(obj@eax, partBits) -> cdecl. Detoured over sub_60B790.
__declspec(naked) void W_DObjCalcSkel()
{
	__asm
	{
		push dword ptr [esp + 4]
		push eax
		call T4_Reconstructed::DObjCalcSkel
		add  esp, 8
		ret
	}
}

// @wrapper — usercall(info@ecx, animInfo@eax, weightScale, rotTransArray) -> cdecl. Detoured over sub_612E00.
__declspec(naked) void W_XAnimCalcLeaf()
{
	__asm
	{
		push dword ptr [esp + 8]
		push dword ptr [esp + 8]
		push eax
		push ecx
		call T4_Reconstructed::XAnimCalcLeaf
		add  esp, 10h
		ret
	}
}

// @wrapper — usercall(parts@eax, modelMap@esi) -> cdecl. Detoured over sub_60CC40.
__declspec(naked) void W_XAnimGetAnimMap()
{
	__asm
	{
		push esi
		push eax
		call T4_Reconstructed::XAnimGetAnimMap
		add  esp, 8
		ret
	}
}

// @wrapper — usercall(boneIndex@eax, obj@edx, partBits) -> cdecl. Detoured over sub_6090D0.
__declspec(naked) void W_DObjGetHierarchyBits()
{
	__asm
	{
		push dword ptr [esp + 4]
		push eax
		push edx
		call T4_Reconstructed::DObjGetHierarchyBits
		add  esp, 0Ch
		ret
	}
}

// @wrapper — usercall(obj@edx, partBits) -> cdecl. Detoured over sub_60C290.
__declspec(naked) void W_DObjCompleteHierarchyBits()
{
	__asm
	{
		push dword ptr [esp + 4]
		push edx
		call T4_Reconstructed::DObjCompleteHierarchyBits
		add  esp, 8
		ret
	}
}

void PatchT4MAM_BoneLimit()
{
	using Detours::X86::DetourFunction;
	const Detours::X86Option J = Detours::X86Option::USE_JUMP;

	DetourFunction(T4M::GetAddress("DObjCreateDuplicateParts"), (uintptr_t)&T4_Reconstructed::DObjCreateDuplicateParts, J);
	DetourFunction(T4M::GetAddress("DObjUnarchive"), (uintptr_t)&T4_Reconstructed::DObjUnarchive, J);
	DetourFunction(T4M::GetAddress("DObjGetHierarchyBits"), (uintptr_t)&W_DObjGetHierarchyBits, J);
	DetourFunction(T4M::GetAddress("DObjCompleteHierarchyBits"), (uintptr_t)&W_DObjCompleteHierarchyBits, J);
	DetourFunction(T4M::GetAddress("DObjCalcSkel"), (uintptr_t)&W_DObjCalcSkel, J);
	DetourFunction(T4M::GetAddress("DObjCalcAnim"), (uintptr_t)&W_DObjCalcAnim, J);
	DetourFunction(T4M::GetAddress("XAnimCalcLeaf"), (uintptr_t)&W_XAnimCalcLeaf, J);
	DetourFunction(T4M::GetAddress("XAnimGetAnimMap"), (uintptr_t)&W_XAnimGetAnimMap, J);
	DetourFunction(T4M::GetAddress("DObjSetRotTransIndex"), (uintptr_t)&W_DObjSetRotTransIndex, J);
	DetourFunction(T4M::GetAddress("DObjSetControlTagAngles"), (uintptr_t)&W_DObjSetControlTagAngles, J);
	DetourFunction(T4M::GetAddress("DObjSetLocalTag"), (uintptr_t)&W_DObjSetLocalTag, J);
	DetourFunction(T4M::GetAddress("DObjGetSurfaces"), (uintptr_t)&W_DObjGetSurfaces, J);
	DetourFunction(T4M::GetAddress("R_MarkUtil_GetDObjAnimMatAndHideParts"), (uintptr_t)&W_R_MarkUtil_GetDObjAnimMatAndHideParts, J);
	DetourFunction(T4M::GetAddress("R_MarkFragments_SceneDObjs"), (uintptr_t)&W_R_MarkFragments_SceneDObjs, J);
	DetourFunction(T4M::GetAddress("R_UpdateSceneEntBounds"), (uintptr_t)&W_R_UpdateSceneEntBounds, J);
	DetourFunction(T4M::GetAddress("DObjGetBasePoseMatrix"), (uintptr_t)&W_DObjGetBasePoseMatrix, J);
	DetourFunction(T4M::GetAddress("DObjTracelinePartBits"), (uintptr_t)&W_DObjTracelinePartBits, J);
	DetourFunction(T4M::GetAddress("DObjGeomTracelinePartBits"), (uintptr_t)&T4_Reconstructed::DObjGeomTracelinePartBits, J);

	// Server pose: vanilla up to 128 bones (turrets were left unmanned by the reconstruction, 2026-11-24).
	static auto gCalcBone = safetyhook::create_inline(T4M::GetAddress("G_DObjCalcBone"), &W_G_DObjCalcBone);
	static auto gCalcPose = safetyhook::create_inline(T4M::GetAddress("G_DObjCalcPose"), &W_G_DObjCalcPose);
	s_gDObjCalcBone = gCalcBone.trampoline().address();
	s_gDObjCalcPose = gCalcPose.trampoline().address();

	static auto traceline = safetyhook::create_inline(T4M::GetAddress("DObjTraceline"), &T4M::DObjTraceline_BoneLimit);
	static auto geomTraceline = safetyhook::create_inline(T4M::GetAddress("DObjGeomTraceline"), &W_DObjGeomTraceline);
	static auto debugBoxes = safetyhook::create_inline(T4M::GetAddress("SV_XModelDebugBoxes"), &T4M::SV_XModelDebugBoxes_BoneLimit);
	s_dobjTraceline = traceline.trampoline().address();
	s_dobjGeomTraceline = geomTraceline.trampoline().address();
	s_xmodelDebugBoxes = debugBoxes.trampoline().address();

	static auto skinSceneDObjModels = safetyhook::create_inline(T4M::GetAddress("R_SkinSceneDObjModels"), &T4M::R_SkinSceneDObjModels_BoneLimit);
	static auto skinXModelCmd = safetyhook::create_inline(T4M::GetAddress("R_SkinXModelCmd"), &T4M::R_SkinXModelCmd_BoneLimit);
	s_skinSceneDObjModels = skinSceneDObjModels.trampoline().address();
	s_skinXModelCmd = skinXModelCmd.trampoline().address();

	static auto gscrHidePart = safetyhook::create_inline(T4M::GetAddress("GScr_HidePart"), &T4M::GScr_HidePart_BoneLimit);
	static auto gscrShowPart = safetyhook::create_inline(T4M::GetAddress("GScr_ShowPart"), &T4M::GScr_ShowPart_BoneLimit);
	static auto gscrShowAllParts = safetyhook::create_inline(T4M::GetAddress("GScr_ShowAllParts"), &T4M::GScr_ShowAllParts_BoneLimit);
	s_gscrHidePart = gscrHidePart.trampoline().address();
	s_gscrShowPart = gscrShowPart.trampoline().address();
	s_gscrShowAllParts = gscrShowAllParts.trampoline().address();

	static auto clSkelForBones = safetyhook::create_inline(T4M::GetAddress("CL_DObjCreateSkelForBones"), &W_CL_DObjCreateSkelForBones);
	static auto clSkelForBone = safetyhook::create_inline(T4M::GetAddress("CL_DObjCreateSkelForBone"), &W_CL_DObjCreateSkelForBone);
	static auto svSkelForBones = safetyhook::create_inline(T4M::GetAddress("SV_DObjCreateSkelForBones"), &W_SV_DObjCreateSkelForBones);
	static auto svSkelForBone = safetyhook::create_inline(T4M::GetAddress("SV_DObjCreateSkelForBone"), &W_SV_DObjCreateSkelForBone);
	s_clSkelForBones = clSkelForBones.trampoline().address();
	s_clSkelForBone = clSkelForBone.trampoline().address();
	s_svSkelForBones = svSkelForBones.trampoline().address();
	s_svSkelForBone = svSkelForBone.trampoline().address();

	// XAnimCalc: calc buffer of CALC_MATS matrices instead of 0x300.
	Memory::VP::Patch<uint32_t>(T4M::GetAddress("XAnimCalc_calcBufferCap_613916"), CALC_MATS);
	Memory::VP::Patch<uint32_t>(T4M::GetAddress("XAnimCalc_calcBufferCap_613A29"), CALC_MATS);

	// Readers of XAnimCalcAnimInfo::ignorePartBits (vanilla +0x6010).
	const uint32_t ignoreOffset = offsetof(CalcAnimInfo, ignorePartBits);
	static const char* const ignoreSites[] = {
		"XAnimCalcInfo_ignore_611524", "XAnimCalcInfo_ignore_612F28", "XAnimCalcInfo_ignore_612FBB",
		"XAnimCalcInfo_ignore_613047", "XAnimCalcInfo_ignore_6130DB", "XAnimCalcInfo_ignore_613198",
		"XAnimCalcInfo_ignore_613264", "XAnimCalcInfo_ignore_6133B4", "XAnimCalcInfo_ignore_613548",
	};
	for (const char* site : ignoreSites)
		Memory::VP::Patch<uint32_t>(T4M::GetAddress(site), ignoreOffset);
}
