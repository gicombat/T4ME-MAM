#pragma once

namespace T4
{
	namespace engine
	{
		// Function
		WEAK symbol<void*(const char* name, void* alloc_cb)>Anim_RegisterByName{ "Anim_RegisterByName" };
		WEAK symbol<void(void* tree, int slot_idx)> Anim_AddTreeSlot{ "Anim_AddTreeSlot" };

		// Variable
		WEAK symbol<void> AnimAllocCb{ "AnimAllocCb" };		

		// --- AI limit phase 8.2 (DObj) ------------------------------
		// WaW sub_60FAE0 — usercall(obj@ecx, header@eax, buffer@stack) ; retn, caller cleans 4.
		// Buffer size 0x800 is hardcoded in the callee.
		inline void DObjDisplayAnimToBuffer(const void* obj, const char* header, char* buffer)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("DObjDisplayAnimToBuffer"));
			__asm
			{
				push buffer
				mov  ecx, obj
				mov  eax, header
				call fn
				add  esp, 4
			}
		}

		// --- Bones per DObj 128 -> 200 (plans/plan_bone_limit_assembly_increase.md) ---
		WEAK symbol<void(DObjModel_s* dobjModels, unsigned int numModels)> DObjDumpCreationInfo{ "DObjDumpCreationInfo" };
		WEAK symbol<void(const DObj_s* obj, XAnimInfo* info, float weightScale, int bClear, int bNormQuat,
			void* animInfo, int rotTransArrayIndex, DObjAnimMat* rotTransArray)> XAnimCalc{ "XAnimCalc" };
		WEAK symbol<void(const XModel* model, DSkel* skel, int minBoneIndex, int* calcPartBits,
			int* controlPartBits)> CalcSkelNonRootBones{ "CalcSkelNonRootBones" };

		// WaW sub_609340 — usercall(obj@esi, tree@edi, dobjModels, numModels, entnum) ; caller cleans 12.
		inline void DObjCreate(DObjModel_s* dobjModels, unsigned int numModels, XAnimTree_s* tree, DObj_s* obj, int entnum)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("DObjCreate"));
			__asm
			{
				push entnum
				push numModels
				push dobjModels
				mov  esi, obj
				mov  edi, tree
				call fn
				add  esp, 0Ch
			}
		}

		// WaW sub_60BEA0 — usercall(boneInfo@edx, obj) ; caller cleans 4. One pointer per bone.
		inline void DObjGetBoneInfo(const DObj_s* obj, XBoneInfo** boneInfo)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("DObjGetBoneInfo"));
			__asm
			{
				push obj
				mov  edx, boneInfo
				call fn
				add  esp, 4
			}
		}

		// WaW sub_60BDC0 — usercall(obj@edi, origin@eax, scale, lods) ; caller cleans 8.
		inline void DObjGetSurfaceData(const DObj_s* obj, const float* origin, float scale, char* lods)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("DObjGetSurfaceData"));
			__asm
			{
				push lods
				push scale
				mov  edi, obj
				mov  eax, origin
				call fn
				add  esp, 8
			}
		}

		// WaW sub_60B940 — usercall(mat@edx, obj, partBits) ; caller cleans 8.
		inline void DObjCalcBaseAnim(const DObj_s* obj, DObjAnimMat* mat, int* partBits)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("DObjCalcBaseAnim"));
			__asm
			{
				push partBits
				push obj
				mov  edx, mat
				call fn
				add  esp, 8
			}
		}

		// WaW sub_6099B0 — usercall(obj@edi) -> eax.
		inline int DObjBad(const DObj_s* obj)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("DObjBad"));
			int result;
			__asm
			{
				mov  edi, obj
				call fn
				mov  result, eax
			}
			return result;
		}

		// WaW sub_60C0E0 — usercall(obj@ecx, boneIndex@eax, trans@edi, angles) ; caller cleans 4.
		inline void DObjSetLocalTagInternal(const DObj_s* obj, int boneIndex, const float* trans, const float* angles)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("DObjSetLocalTagInternal"));
			__asm
			{
				push angles
				mov  ecx, obj
				mov  eax, boneIndex
				mov  edi, trans
				call fn
				add  esp, 4
			}
		}

		// WaW sub_60AAA0 — usercall(pos@eax, skel@ecx, model, minBoneIndex) -> pos@eax ; caller cleans 8.
		inline const unsigned char* CalcSkelDuplicateBones(const XModel* model, DSkel* skel, int minBoneIndex, const unsigned char* pos)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("CalcSkelDuplicateBones"));
			const unsigned char* result;
			__asm
			{
				push minBoneIndex
				push model
				mov  ecx, skel
				mov  eax, pos
				call fn
				add  esp, 8
				mov  result, eax
			}
			return result;
		}

		// WaW sub_60AB10 — usercall(model@eax, minBoneIndex@ecx, skel, calcPartBits) ; caller cleans 8.
		inline void CalcSkelRootBonesNoParentOrDuplicate(const XModel* model, DSkel* skel, int minBoneIndex, int* calcPartBits)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("CalcSkelRootBonesNoParentOrDuplicate"));
			__asm
			{
				push calcPartBits
				push skel
				mov  ecx, minBoneIndex
				mov  eax, model
				call fn
				add  esp, 8
			}
		}

		// WaW sub_60AC40 — usercall(model@eax, modelParent@ecx, skel, minBoneIndex, calcPartBits, controlPartBits) ; caller cleans 16.
		inline void CalcSkelRootBonesWithParent(const XModel* model, DSkel* skel, int minBoneIndex, unsigned int modelParent,
			int* calcPartBits, int* controlPartBits)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("CalcSkelRootBonesWithParent"));
			__asm
			{
				push controlPartBits
				push calcPartBits
				push minBoneIndex
				push skel
				mov  ecx, modelParent
				mov  eax, model
				call fn
				add  esp, 10h
			}
		}

		// WaW sub_611570 — usercall(weightScale@xmm0, animToModel@esi, parts, rotTransArray, ignorePartBits) ; caller cleans 12.
		inline void XAnimCalcNonLoopEnd(const XAnimParts* parts, const unsigned char* animToModel, float weightScale,
			DObjAnimMat* rotTransArray, const unsigned int* ignorePartBits)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("XAnimCalcNonLoopEnd"));
			__asm
			{
				push  ignorePartBits
				push  rotTransArray
				push  parts
				mov   esi, animToModel
				movss xmm0, weightScale
				call  fn
				add   esp, 0Ch
			}
		}

		// WaW sub_614120 (byte frame indices) / sub_6152F0 (word frame indices) —
		// usercall(time@xmm1, weightScale@xmm2, parts, animToModel, rotTransArray, ignorePartBits) ; caller cleans 16.
		inline void XAnimCalcParts(const char* key, const XAnimParts* parts, const unsigned char* animToModel,
			DObjAnimMat* rotTransArray, const unsigned int* ignorePartBits, float time, float weightScale)
		{
			void* fn = reinterpret_cast<void*>(T4M::GetAddress(key));
			__asm
			{
				push  ignorePartBits
				push  rotTransArray
				push  animToModel
				push  parts
				movss xmm1, time
				movss xmm2, weightScale
				call  fn
				add   esp, 10h
			}
		}

		// WaW sub_455B20 — usercall(mat@ecx, out@edx, in) ; caller cleans 4.
		inline void MatrixTransformVectorQuatTrans(const float* in, const DObjAnimMat* mat, float* out)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("MatrixTransformVectorQuatTrans"));
			__asm
			{
				push in
				mov  ecx, mat
				mov  edx, out
				call fn
				add  esp, 4
			}
		}

		// WaW sub_60A3B0 — usercall(mat@eax, out@ecx, in) ; caller cleans 4.
		inline void InvMatrixTransformVectorQuatTrans(const float* in, const DObjAnimMat* mat, float* out)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("InvMatrixTransformVectorQuatTrans"));
			__asm
			{
				push in
				mov  eax, mat
				mov  ecx, out
				call fn
				add  esp, 4
			}
		}

		// WaW sub_56DB70 — usercall(mat@ecx, out@eax) ; out = float[4][3].
		inline void ConvertQuatToInverseMat(const DObjAnimMat* mat, float (*out)[3])
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("ConvertQuatToInverseMat"));
			__asm
			{
				mov  ecx, mat
				mov  eax, out
				call fn
			}
		}

		// WaW sub_43FE30 — usercall(mat@ecx, out@eax) ; out = float[3][3].
		inline void ConvertQuatToMat(const DObjAnimMat* mat, float (*out)[3])
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("ConvertQuatToMat"));
			__asm
			{
				mov  ecx, mat
				mov  eax, out
				call fn
			}
		}

		// WaW sub_60C420 — usercall(obj@ecx, name, index) -> found ; caller cleans 8.
		inline int DObjGetBoneIndex(const DObj_s* obj, unsigned int name, unsigned char* index)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("DObjGetBoneIndex"));
			int result;
			__asm
			{
				push index
				push name
				mov  ecx, obj
				call fn
				add  esp, 8
				mov  result, eax
			}
			return result;
		}

		// WaW sub_60A770 — usercall(obj@ecx, modelName, name, index) -> found ; caller cleans 12.
		inline int DObjGetModelBoneIndex(const DObj_s* obj, const char* modelName, unsigned int name, unsigned char* index)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("DObjGetModelBoneIndex"));
			int result;
			__asm
			{
				push index
				push name
				push modelName
				mov  ecx, obj
				call fn
				add  esp, 0Ch
				mov  result, eax
			}
			return result;
		}

		// --- Client pose (plans/plan_weapon_sling_physics.md) ---------------
		// WaW sub_60B790 — usercall(obj@eax, partBits@stack) ; caller cleans 4.
		inline void DObjCalcSkel(const DObj_s* obj, int* partBits)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("DObjCalcSkel"));
			__asm
			{
				push partBits
				mov  eax, obj
				call fn
				add  esp, 4
			}
		}

		// WaW sub_478B80 — usercall(obj@esi, partBits@stack, pMatOut@stack) -> eax ; caller cleans 8.
		// Nonzero = nothing to compute (bones up to date, or no skel memory left).
		inline int CL_DObjCreateSkelForBones(const DObj_s* obj, int* partBits, DObjAnimMat** pMatOut)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("CL_DObjCreateSkelForBones"));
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
			return result;
		}

		// WaW sub_63B380 — usercall(obj@esi, boneIndex@edx) -> eax.
		inline int CL_DObjCreateSkelForBone(const DObj_s* obj, int boneIndex)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("CL_DObjCreateSkelForBone"));
			int result;
			__asm
			{
				mov  esi, obj
				mov  edx, boneIndex
				call fn
				mov  result, eax
			}
			return result;
		}

		// WaW sub_60C290 — usercall(obj@edx, partBits@stack) ; caller cleans 4.
		inline void DObjCompleteHierarchyBits(const DObj_s* obj, int* partBits)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("DObjCompleteHierarchyBits"));
			__asm
			{
				push partBits
				mov  edx, obj
				call fn
				add  esp, 4
			}
		}

		// WaW sub_6090D0 — usercall(boneIndex@eax, obj@edx, partBits@stack) ; caller cleans 4.
		inline void DObjGetHierarchyBits(const DObj_s* obj, int boneIndex, int* partBits)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("DObjGetHierarchyBits"));
			__asm
			{
				push partBits
				mov  eax, boneIndex
				mov  edx, obj
				call fn
				add  esp, 4
			}
		}
	}
}