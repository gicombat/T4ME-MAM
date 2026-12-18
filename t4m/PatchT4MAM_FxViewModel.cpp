// FX model elements flagged drawWithViewModel are drawn like the view model (gfxEnt renderFxFlags depth hack):
// vanilla FX_DrawElem_Model sub_4A38C0 adds every model through R_FilterXModelIntoScene sub_6E3470, which pins
// gfxEntIndex to 0, so the gun and hands (view model depth range) always hide them.
#include "StdInc.h"
#include "t4_headers.h"
#include "T4.h"
#include <cstddef>

using namespace T4::engine;

static_assert(sizeof(GfxSceneModel) == 0x48, "GfxSceneModel");
static_assert(offsetof(GfxSceneModel, gfxEntIndex) == 0x2C, "GfxSceneModel::gfxEntIndex");
static_assert(offsetof(GfxSceneModel, lightingOrigin) == 0x38, "GfxSceneModel::lightingOrigin");
static_assert(sizeof(DpvsView) == 0x120, "DpvsView");
static_assert(offsetof(DpvsView, frustumPlaneCount) == 0x11C, "DpvsView::frustumPlaneCount");
static_assert(sizeof(GfxEntity) == 0x18, "GfxEntity");

namespace T4M
{
	// @modified — sub_6E3470 R_FilterXModelIntoScene with CoD4's renderFxFlags restored: a non-zero value gets a
	// gfxEnt (init of R_AddDObjToScene sub_6DA340, modelRadius left as is), else gfxEntIndex 0 as vanilla.
	extern "C" void __cdecl R_FilterXModelIntoSceneFlags(const XModel* model, const GfxScaledPlacement* placement,
		unsigned int renderFxFlags, unsigned __int16* cachedLightingHandle)
	{
		const float radius = model->radius * placement->scale;
		const DpvsView* view = &dpvsGlob_views[*scene_dpvs_localClientNum * 3];
		const bool noCull = (*r_warm_dpvs)->current.enabled;
		unsigned char sceneEntVisData[3];
		unsigned int cullCount = 0;
		for (unsigned int viewIndex = 0; viewIndex < 3; ++viewIndex, ++view)
		{
			bool culled = false;
			if (!noCull)
			{
				for (int planeIndex = 0; planeIndex < view->frustumPlaneCount; ++planeIndex)
				{
					const float* coeffs = view->frustumPlanes[planeIndex].coeffs;
					float dist = coeffs[1] * placement->base.origin[1] + coeffs[2] * placement->base.origin[2];
					dist += coeffs[0] * placement->base.origin[0];
					dist += coeffs[3];
					dist += radius;
					if (0.0f >= dist)
					{
						culled = true;
						break;
					}
				}
			}
			if (culled)
			{
				++cullCount;
				sceneEntVisData[viewIndex] = 2;
			}
			else
			{
				sceneEntVisData[viewIndex] = 1;
			}
		}
		if (cullCount == 3)
			return;

		unsigned __int16 gfxEntIndex = 0;
		if (renderFxFlags)
		{
			const unsigned int entIndex = static_cast<unsigned int>(InterlockedExchangeAdd(
				reinterpret_cast<volatile LONG*>(*frontEndDataOut + FRONTEND_GFXENTCOUNT_OFS), 1));
			BYTE* fe = *frontEndDataOut;
			if (entIndex >= GFX_MAX_GFX_ENTS)
			{
				*reinterpret_cast<unsigned int*>(fe + FRONTEND_GFXENTCOUNT_OFS) = GFX_MAX_GFX_ENTS;
				R_WarnOncePerFrame(2, GFX_MAX_GFX_ENTS);
				return;
			}
			GfxEntity* gfxEnt = &reinterpret_cast<GfxEntity*>(fe + FRONTEND_GFXENTS_OFS)[entIndex];
			gfxEnt->materialTime = 0.0f;
			gfxEnt->destructibleBurnAmount = 0.0f;
			gfxEnt->destructibleFadeAmount = 0.0f;
			gfxEnt->renderFxFlags = renderFxFlags;
			gfxEnt->wetness = 0.0f;
			gfxEntIndex = static_cast<unsigned __int16>(entIndex);
		}

		const unsigned int sceneModelIndex = static_cast<unsigned int>(InterlockedExchangeAdd(&scene_sceneModelCount, 1));
		if (sceneModelIndex >= static_cast<unsigned int>((*r_modelLimit)->current.integer))
		{
			*scene_sceneModelCount = (*r_modelLimit)->current.integer;
			R_WarnOncePerFrame(1, (*r_modelLimit)->current.integer);
		}
		if (sceneModelIndex >= GFX_MAX_SCENE_MODELS)
			return;

		GfxSceneModel* sceneModel = &scene_sceneModel[sceneModelIndex];
		sceneModel->model = model;
		sceneModel->gfxEntIndex = gfxEntIndex;
		sceneModel->placement = *placement;
		sceneModel->entnum = static_cast<unsigned __int16>(*gfxCfg_entnumNone);
		sceneModel->cachedLightingHandle = cachedLightingHandle;
		sceneModel->radius = radius;
		sceneModel->lightingOrigin[0] = sceneModel->placement.base.origin[0];
		sceneModel->lightingOrigin[1] = sceneModel->placement.base.origin[1];
		sceneModel->lightingOrigin[2] = sceneModel->placement.base.origin[2];
		sceneModel->lightingOrigin[2] = sceneModel->lightingOrigin[2] + 4.0f;
		for (unsigned int viewIndex = 0; viewIndex < 3; ++viewIndex)
			scene_sceneModelVisData[viewIndex * GFX_MAX_SCENE_MODELS + sceneModelIndex] = sceneEntVisData[viewIndex];
	}

	// @new — the model call of FX_DrawElem_Model.
	extern "C" void __cdecl FX_DrawElem_Model_Filter(const XModel* model, const GfxScaledPlacement* placement,
		unsigned __int16* cachedLightingHandle, const FxElemDef* elemDef)
	{
		if ((elemDef->flags & FX_ELEM_DRAW_WITH_VIEWMODEL) && fx_drawModelsWithViewModel->current.enabled)
			R_FilterXModelIntoSceneFlags(model, placement, GFX_RENDERFX_DEPTHHACK, cachedLightingHandle);
		else
			R_FilterXModelIntoScene(model, placement, cachedLightingHandle);
	}

	// @wrapper — call site sub_4A38C0+0xC6 (cdecl, caller cleans 12): FxDrawState in edi, elemDef at +0xC.
	extern "C" __declspec(naked) void FX_DrawElem_Model_FilterStub()
	{
		__asm
		{
			mov     eax, [edi+0Ch]
			push    eax
			push    dword ptr [esp+10h]
			push    dword ptr [esp+10h]
			push    dword ptr [esp+10h]
			call    T4M::FX_DrawElem_Model_Filter
			add     esp, 10h
			retn
		}
	}
}

void PatchT4MAM_FxViewModel()
{
	Detours::X86::DetourFunction(T4M::GetAddress("FX_DrawElem_Model_call_4A3986"),
		(uintptr_t)&T4M::FX_DrawElem_Model_FilterStub, Detours::X86Option::USE_CALL);
}
