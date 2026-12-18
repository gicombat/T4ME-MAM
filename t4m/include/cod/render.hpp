#pragma once

namespace T4
{
	namespace engine
	{
		// WaW sub_4A70D0 — usercall(mat@ecx, out@eax).
		inline void ConvertQuatToSkelMat(const DObjAnimMat* mat, DObjSkelMat* out)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("ConvertQuatToSkelMat"));
			__asm
			{
				mov  ecx, mat
				mov  eax, out
				call fn
			}
		}

		// WaW sub_6D3AA0 R_MarkFragments_AnimatedXModel — usercall(markInfo@esi, model@eax, hidePartBits, boneIndex,
		// boneMatrix, markContext) -> al ; caller cleans 16.
		// Tests the hidden bones through the pointer: an 8-word buffer serves DObjs above 128 bones.
		inline bool R_MarkFragments_AnimatedXModel(void* markInfo, const XModel* model, const unsigned int* hidePartBits,
			int boneIndex, const DObjAnimMat* boneMatrix, void* markContext)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("R_MarkFragments_AnimatedXModel"));
			unsigned char result;
			__asm
			{
				push markContext
				push boneMatrix
				push boneIndex
				push hidePartBits
				mov  esi, markInfo
				mov  eax, model
				call fn
				add  esp, 10h
				mov  result, al
			}
			return result != 0;
		}

		// --- Skinning (sub_71E040 / sub_747D90 above 128 bones) ---------------
		// WaW sub_4A7210 — usercall(mat@ecx, out@eax).
		inline void ConvertQuatToInverseSkelMat(const DObjAnimMat* mat, DObjSkelMat* out)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("ConvertQuatToInverseSkelMat"));
			__asm
			{
				mov  ecx, mat
				mov  eax, out
				call fn
			}
		}

		// WaW sub_747B40 — usercall(mat1@eax, out@ecx, mat0) ; caller cleans 4. out = mat0 * mat1.
		inline void R_MultiplySkelMat(const DObjSkelMat* mat0, const DObjSkelMat* mat1, DObjSkelMat* out)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("R_MultiplySkelMat"));
			__asm
			{
				push mat0
				mov  eax, mat1
				mov  ecx, out
				call fn
				add  esp, 4
			}
		}

		// WaW sub_747AC0 — usercall(boneMatrix@eax, skinnedVert@ecx, normalOut@esi, normalIn@edi, xsurf) ; caller cleans 4.
		inline void R_SkinXSurfaceSkinnedSse(const XSurface* xsurf, const DObjSkelMat* boneMatrix, void* normalIn,
			void* normalOut, void* skinnedVert)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("R_SkinXSurfaceSkinnedSse"));
			__asm
			{
				push xsurf
				mov  eax, boneMatrix
				mov  ecx, skinnedVert
				mov  esi, normalOut
				mov  edi, normalIn
				call fn
				add  esp, 4
			}
		}

		// WaW sub_747550 — usercall(skinnedVert@edx, xsurf, boneMatrix) ; caller cleans 8.
		inline void R_SkinXSurfaceRigid(const XSurface* xsurf, const DObjSkelMat* boneMatrix, void* skinnedVert)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("R_SkinXSurfaceRigid"));
			__asm
			{
				push boneMatrix
				push xsurf
				mov  edx, skinnedVert
				call fn
				add  esp, 8
			}
		}

		WEAK symbol<void(const void* verts0, const void* vertInfo, const DObjSkelMat* boneMatrix, void* skinnedVert)>
			R_SkinXSurfaceWeight{ "R_SkinXSurfaceWeight" };

		// WaW sub_71DDB0 — usercall(info@ecx, numSkinnedVerts@edx, surfPos@edi, obj, surface) -> record size ; caller cleans 8.
		inline int R_PreSkinXSurface(const DObj_s* obj, const XSurface* surface, const GfxModelSurfaceInfo* info,
			unsigned int* numSkinnedVerts, void* surfPos)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("R_PreSkinXSurface"));
			int result;
			__asm
			{
				push surface
				push obj
				mov  ecx, info
				mov  edx, numSkinnedVerts
				mov  edi, surfPos
				call fn
				add  esp, 8
				mov  result, eax
			}
			return result;
		}

		// WaW sub_71DD20 — usercall(numVerts@eax) -> offset, or -1.
		inline int R_AllocSkinnedCachedVerts(unsigned int numVerts)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("R_AllocSkinnedCachedVerts"));
			int result;
			__asm
			{
				mov  eax, numVerts
				call fn
				mov  result, eax
			}
			return result;
		}

		WEAK symbol<void(int warnType, ...)> R_WarnOncePerFrame{ "R_WarnOncePerFrame" };

		// sub_6E3470 — CoD4's renderFxFlags argument is gone: the scene model always gets gfxEntIndex 0.
		WEAK symbol<void(const XModel* model, const GfxScaledPlacement* placement, unsigned __int16* cachedLightingHandle)>
			R_FilterXModelIntoScene{ "R_FilterXModelIntoScene" };

		constexpr unsigned int GFX_MAX_SCENE_MODELS = 0x400;
		constexpr unsigned int GFX_MAX_GFX_ENTS = 0x80;
		// GfxEntity::renderFxFlags bit read as depthHack (camera surfs sub_6E1680, backend sub_74006F / sub_73F580).
		constexpr unsigned int GFX_RENDERFX_DEPTHHACK = 2;
		// FxElemDef::flags "drawWithViewModel" (efx flag table 0x83E5A0).
		constexpr int FX_ELEM_DRAW_WITH_VIEWMODEL = 0x800;

		// WaW sub_71F030 — usercall(type@eax, data) ; caller cleans 4.
		inline void R_AddWorkerCmd(int cmdType, const void* data)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("R_AddWorkerCmd"));
			__asm
			{
				push data
				mov  eax, cmdType
				call fn
				add  esp, 4
			}
		}
	}
}

namespace T4
{
	namespace engine
	{
		// sub_6D6AD0 — renderer init. Called from Com_PostInit_Video (sub_644BE0+0x7D).
		WEAK symbol<void()>R_Init{ "R_Init" };
		WEAK symbol<void()> CL_BeginRegistration{ "CL_BeginRegistration" };
		WEAK symbol<void()> CL_ClearState{ "CL_ClearState" };

		// sub_6FC7A0 — called by R_InitGlobalStructs, between the two memsets
		// and the identity setup (CoD4 gfx_d3d/r_init.cpp:4179).
		WEAK symbol<void()> RB_InitBackendGlobalStructs{ "RB_InitBackendGlobalStructs" };

		// Renderer global structs. sizeof(rg) = 0x2430, sizeof(rgp) = 0x2280.
		//   rg  + 0x00 .. 0xFF   identityViewParms: 4 consecutive mat4x4
		//   rg  + 0x164          materialHashTable[2048]
		//   rg  + 0x234C         identityPlacement: quat[4], origin[3], scale
		//   rgp + 0x00           sortedMaterials[2048]  (RELOCATED, see PatchT4MemoryLimits.cpp)
		//   rgp + 0x2004         materialCount
		WEAK symbol<BYTE> rg{ "rg" };
		WEAK symbol<BYTE> rgp{ "rgp" };
		WEAK symbol<float> rg_identityPlacement{ "rg_identityPlacement" };
		WEAK symbol<const float> identityMatrix44{ "identityMatrix44" };

		// Set by R_InitGlobalStructs; no equivalent in the CoD4 body — WaW-only
		// state, subsystem not identified.
		WEAK symbol<DWORD> r_globals_3BED830{ "r_globals_3BED830" };
		WEAK symbol<DWORD> r_globals_3DCB4D0{ "r_globals_3DCB4D0" };
		WEAK symbol<DWORD> r_globals_463E3C8{ "r_globals_463E3C8" };

		// sub_6EBA90 — caller holds cinematicCritSect (WaW inlines R_Cinematic_StartPlayback).
		WEAK symbol<void(const char* name, unsigned int playbackFlags, float volume)> R_Cinematic_StartPlayback_Internal{ "R_Cinematic_StartPlayback_Internal" };
		WEAK symbol<CinematicGlob> cinematicGlob{ "cinematicGlob" };
		// s_criticalSections[CRITSECT_CINEMATIC]
		WEAK symbol<CRITICAL_SECTION> cinematicCritSect{ "cinematicCritSect" };

		WEAK symbol<GfxSmodelLightGlob> smodelLightGlob{ "smodelLightGlob" };
		// GfxBackEndData[2], 0x144F00 bytes each
		WEAK symbol<BYTE> s_backEndData{ "s_backEndData" };

		// Naked RB_TessXModelRigid (PatchT4MAM_RigidWetness.cpp), resolved by T4M::InitASMRef().
		// p_ = call target. a_ = address of the global (dvar_t** for the dvars, read through it).
		WEAK void* p_Com_FormatMsg = nullptr;
		WEAK void* p_fprintf = nullptr;
		WEAK void* p_fflush = nullptr;
		WEAK void* p_R_SetGameTime = nullptr;                       // usercall(source@edx, gameTime@xmm3)
		WEAK void* p_R_SetPassPixelShaderStableArguments = nullptr;
		WEAK void* p_R_SetupPassVertexShaderArgs = nullptr;
		WEAK void* p_R_UpdateVertexDecl = nullptr;
		WEAK void* p_R_ChangeDepthRange = nullptr;                  // usercall(state@ecx, depthRangeType@eax)
		WEAK void* p_R_SetupPassCriticalPixelShaderArgs = nullptr;
		WEAK void* p_R_SetupPassPerObjectArgs = nullptr;
		WEAK void* p_R_SetPassShaderObjectArguments = nullptr;      // usercall(arg@eax, context@edi, argCount)
		WEAK void* p_R_DrawXModelRigidSurfLit = nullptr;            // usercall(drawSurfList@eax, ...)
		WEAK void* p_R_DrawXModelRigidSurfCamera = nullptr;         // usercall(drawSurfList@eax, ...)
		WEAK void* p_R_DrawXModelRigidSurf = nullptr;
		WEAK void* p_R_HW_SetViewport = nullptr;                    // usercall(&state->viewport@eax, device@esi, 1 stack float)
		WEAK void* a_r_logFile = nullptr;
		WEAK void* a_r_logFileGlob = nullptr;                       // FILE* fp at +0
		WEAK void* a_s_manualObjectPlacement = nullptr;
		WEAK void* a_r_swrk_override_enable = nullptr;
		WEAK void* a_r_swrk_override_characterCharredAmount = nullptr;
		WEAK void* a_r_swrk_override_wetness = nullptr;
		WEAK void* a_r_burnedDestructibleColor = nullptr;
		WEAK void* a_sc_enable = nullptr;
		WEAK void* a_rgp_whiteImage = nullptr;                      // rgp + 0x200C
		WEAK void* a_gfxRenderTargets_dynamicShadowsImage = nullptr;
	}
} // namespace T4::engine
