// ==========================================================
// T4M project
//
// Component: clientdll
// Purpose: Wetness on rigid DObj surfaces (helmets, any mesh whose vertices all have one
//          bone influence: the linker splits it into one rigid surface per bone).
//          Vanilla RB_TessXModelRigid fills __characterCharredAmount with (charred, 0, 0, 0)
//          where the skinned tess puts |wetness| and the top-down flag in .y / .z.
//          Doc: analysis/wetness_pipeline_RE.md (Etage 3 bis)
// ==========================================================

#include "StdInc.h"
#include "T4.h"
#include "Hooking.h"

// .rdata constants of the vanilla body: dword_826A4C, dword_8AF218, dword_8AF230.
static const float kOne = 1.0f;
static const float kNegZero = -0.0f;
static const float kDepthRangeFar = 0.015625f;
alignas(16) static const unsigned int kAbsMask[4] = { 0x7FFFFFFF, 0x7FFFFFFF, 0x7FFFFFFF, 0x7FFFFFFF };
static const char kLogFmt[] = "--- RB_TessXModelRigid( %s ) ---\n";
static const char kLogStr[] = "%s";

namespace T4M
{
	// @modified — sub_73F580 RB_TessXModelRigid (rb_tessTable entry at 0x82A80C). Asm 1:1 with
	// the vanilla body (labels = vanilla VAs) except the __characterCharredAmount fill at L_73F7C0.
	// Asm rather than C++: six of the callees are __usercall (R_SetGameTime, R_ChangeDepthRange,
	// R_HW_SetViewport, R_SetPassShaderObjectArguments, R_DrawXModelRigidSurfLit / Camera).
	extern "C" __declspec(naked) void RB_TessXModelRigid()
	{
		__asm
		{
			push    ebp
			mov     ebp, esp
			and     esp, 0FFFFFFF8h
			sub     esp, 2Ch
			push    ebx
			push    esi
			mov     esi, [ebp+8]
			mov     ebx, [esi]
			mov     eax, [ebx+1044h]
			mov     ecx, [esi+0Ch]
			mov     edx, [ecx+8]
			mov     [esp+0Ch], eax
			mov     eax, T4::engine::a_r_logFile
			mov     eax, [eax]
			cmp     dword ptr [eax+10h], 0
			push    edi
			mov     edi, [esi+4]
			mov     [esp+2Ch], edi
			mov     [esp+18h], ecx
			mov     [esp+24h], edx
			jz      L_73F60E
			mov     ecx, [edi+0C8h]
			mov     edx, [ecx]
			push    edx
			push    offset kLogFmt
			call    T4::engine::p_Com_FormatMsg
			mov     ecx, T4::engine::a_r_logFile
			mov     ecx, [ecx]
			add     esp, 8
			cmp     dword ptr [ecx+10h], 0
			jz      L_73F60A
			mov     edx, T4::engine::a_r_logFileGlob
			mov     edx, [edx]
			test    edx, edx
			setnz   cl
			test    cl, cl
			jz      L_73F60A
			push    eax
			push    offset kLogStr
			push    edx
			call    T4::engine::p_fprintf
			mov     edx, T4::engine::a_r_logFileGlob
			mov     edx, [edx]
			add     esp, 0Ch
			push    edx
			call    T4::engine::p_fflush
			add     esp, 4
		L_73F60A:
			mov     ecx, [esp+18h]
		L_73F60E:
			mov     eax, [esi+8]
			mov     edx, [ecx+4]
			movss   xmm0, dword ptr [kOne]
			sub     edx, eax
			mov     [esp+14h], edx
			mov     edx, [ecx]
			mov     esi, [edx+eax*8]
			lea     eax, [edx+eax*8]
			mov     [esp+18h], eax
			mov     eax, [eax+4]
			mov     edx, T4::engine::a_s_manualObjectPlacement
			mov     dword ptr [ebx+1310h], edx
			movss   xmm1, dword ptr [ebx+0F10h]
			ucomiss xmm1, xmm0
			mov     [esp+34h], eax
			lahf
			test    ah, 44h
			mov     [esp+30h], esi
			jp      L_73F696
			movss   xmm1, dword ptr [ebx+0F14h]
			ucomiss xmm1, xmm0
			lahf
			test    ah, 44h
			jp      L_73F696
			movss   xmm1, dword ptr [ebx+0F18h]
			ucomiss xmm1, xmm0
			lahf
			test    ah, 44h
			jp      L_73F696
			movss   xmm1, dword ptr [ebx+0F1Ch]
			ucomiss xmm1, xmm0
			lahf
			test    ah, 44h
			jp      L_73F696
			mov     dword ptr [esp+1Ch], 0
			mov     edx, 1
			jmp     L_73F6C6
		L_73F696:
			mov     edx, 1
			movss   dword ptr [ebx+0F10h], xmm0
			movss   dword ptr [ebx+0F14h], xmm0
			movss   dword ptr [ebx+0F18h], xmm0
			movss   dword ptr [ebx+0F1Ch], xmm0
			add     [ebx+1292h], dx
			mov     [esp+1Ch], edx
		L_73F6C6:
			cmp     dword ptr [ecx+28h], 0
			jz      L_73FA87
			mov     ecx, [esp+10h]
			xorps   xmm0, xmm0
			and     esi, 0FFFFh
			lea     eax, [ecx+esi*4]
			movzx   eax, word ptr [eax+0Eh]
			xor     esi, esi
			cmp     eax, esi
			jz      L_73F739
			lea     eax, [eax+eax*2]
			movss   xmm4, dword ptr [ecx+eax*8+13B164h]
			movss   xmm2, dword ptr [ecx+eax*8+13B16Ch]
			lea     eax, [ecx+eax*8+13B160h]
			mov     ecx, [eax]
			and     ecx, 2
			mov     [esp+10h], ecx
			mov     ecx, T4::engine::a_r_swrk_override_enable
			mov     ecx, [ecx]
			cmp     byte ptr [ecx+10h], 0
			jz      L_73F72D
			mov     ecx, T4::engine::a_r_swrk_override_characterCharredAmount
			mov     ecx, [ecx]
			movss   xmm1, dword ptr [ecx+10h]
			movss   xmm5, dword ptr [eax+14h]
			jmp     L_73F749
		L_73F72D:
			movss   xmm1, dword ptr [eax+8]
			movss   xmm5, dword ptr [eax+14h]
			jmp     L_73F749
		L_73F739:
			mov     [esp+10h], esi
			movaps  xmm4, xmm0
			movaps  xmm1, xmm0
			movaps  xmm2, xmm0
			movaps  xmm5, xmm0
		L_73F749:
			mov     eax, T4::engine::a_r_burnedDestructibleColor
			mov     eax, [eax]
			movss   xmm6, dword ptr [ebx+0EE0h]
			movss   xmm3, dword ptr [eax+10h]
			ucomiss xmm6, xmm1
			lahf
			test    ah, 44h
			jp      L_73F797
			movss   xmm6, dword ptr [ebx+0EE4h]
			ucomiss xmm6, xmm3
			lahf
			test    ah, 44h
			jp      L_73F797
			movss   xmm6, dword ptr [ebx+0EE8h]
			ucomiss xmm6, xmm2
			lahf
			test    ah, 44h
			jp      L_73F797
			movss   xmm6, dword ptr [ebx+0EECh]
			ucomiss xmm6, xmm0
			lahf
			test    ah, 44h
			jnp     L_73F7C0
		L_73F797:
			movss   dword ptr [ebx+0EE0h], xmm1
			movss   dword ptr [ebx+0EE4h], xmm3
			movss   dword ptr [ebx+0EE8h], xmm2
			movss   dword ptr [ebx+0EECh], xmm0
			add     [ebx+128Ch], dx
			mov     esi, edx
		L_73F7C0:
			// @modified — c61.y = |wetness| (or r_swrk_override_wetness), c61.z = wetness < 0,
			// as the skinned tess 0x73E9E0 (loc_73EBF0..loc_73EC52). Vanilla writes 0 for both.
			// eax is dead here; xmm6 / xmm7 are not read again by this function.
			movaps  xmm6, xmm5
			andps   xmm6, xmmword ptr [kAbsMask]
			mov     eax, T4::engine::a_r_swrk_override_enable
			mov     eax, [eax]
			cmp     byte ptr [eax+10h], 0
			jz      L_T4M_NoWetOverride
			mov     eax, T4::engine::a_r_swrk_override_wetness
			mov     eax, [eax]
			movss   xmm6, dword ptr [eax+10h]
		L_T4M_NoWetOverride:
			movss   xmm7, dword ptr [kOne]
			comiss  xmm0, xmm5
			ja      L_T4M_WetTopDown
			movaps  xmm7, xmm0
		L_T4M_WetTopDown:
			movss   xmm3, dword ptr [ebx+0F20h]
			ucomiss xmm3, xmm1
			lahf
			test    ah, 44h
			jp      L_73F80B
			movss   xmm3, dword ptr [ebx+0F24h]
			ucomiss xmm3, xmm6
			lahf
			test    ah, 44h
			jp      L_73F80B
			movss   xmm3, dword ptr [ebx+0F28h]
			ucomiss xmm3, xmm7
			lahf
			test    ah, 44h
			jp      L_73F80B
			movss   xmm3, dword ptr [ebx+0F2Ch]
			ucomiss xmm3, xmm0
			lahf
			test    ah, 44h
			jp      L_73F80B
			xor     eax, eax
			lea     edx, [eax+1]
			jmp     L_73F839
		L_73F80B:
			mov     edx, 1
			movss   dword ptr [ebx+0F20h], xmm1
			movss   dword ptr [ebx+0F24h], xmm6
			movss   dword ptr [ebx+0F28h], xmm7
			movss   dword ptr [ebx+0F2Ch], xmm0
			add     [ebx+1294h], dx
			mov     eax, edx
		L_73F839:
			or      esi, eax
			ucomiss xmm4, dword ptr [ebx+1368h]
			lahf
			test    ah, 44h
			movss   dword ptr [ebx+136Ch], xmm1
			movss   dword ptr [ebx+1370h], xmm2
			movss   dword ptr [ebx+1374h], xmm5
			jp      L_73F86A
			mov     dword ptr [esp+0Ch], 0
			jmp     L_73F892
		L_73F86A:
			movss   xmm3, dword ptr [ebx+1348h]
			mov     edx, ebx
			movss   dword ptr [ebx+1368h], xmm4
			subss   xmm3, xmm4
			call    T4::engine::p_R_SetGameTime
			mov     dword ptr [esp+0Ch], 1
			mov     edx, 1
		L_73F892:
			mov     eax, [esp+1Ch]
			or      eax, esi
			or      [esp+0Ch], eax
			mov     eax, [edi+0D4h]
			mov     cl, [eax+0Eh]
			test    cl, cl
			mov     [esp+1Ch], ebx
			mov     [esp+20h], edi
			jz      L_73F8D8
			movzx   edx, byte ptr [eax+0Dh]
			movzx   esi, byte ptr [eax+0Ch]
			mov     eax, [eax+10h]
			add     edx, esi
			lea     edx, [eax+edx*8]
			movzx   eax, cl
			push    edx
			push    eax
			lea     ecx, [esp+24h]
			push    ecx
			call    T4::engine::p_R_SetPassPixelShaderStableArguments
			add     esp, 0Ch
			mov     edx, 1
		L_73F8D8:
			cmp     dword ptr [esp+0Ch], 0
			jz      L_73F8EE
			push    edi
			push    ebx
			call    T4::engine::p_R_SetupPassVertexShaderArgs
			add     esp, 8
			mov     edx, 1
		L_73F8EE:
			mov     eax, [esp+10h]
			cmp     eax, [ebx+1318h]
			jz      L_73F934
			movss   xmm0, dword ptr [kNegZero]
			subss   xmm0, dword ptr [ebx+0C8Ch]
			add     [ebx+12EEh], dx
			add     [ebx+12F2h], dx
			add     [ebx+12F4h], dx
			movss   dword ptr [ebx+0C8Ch], xmm0
			add     [ebx+1240h], dx
			mov     [ebx+1318h], eax
		L_73F934:
			push    edi
			mov     [edi+98h], edx
			call    T4::engine::p_R_UpdateVertexDecl
			mov     eax, [esp+14h]
			add     esp, 4
			cmp     eax, [edi+0DCh]
			jz      L_73F956
			mov     ecx, edi
			call    T4::engine::p_R_ChangeDepthRange
		L_73F956:
			cmp     dword ptr [esp+24h], 8
			jnz     L_73FA3A
			mov     eax, T4::engine::a_sc_enable
			mov     eax, [eax]
			cmp     byte ptr [eax+10h], 0
			mov     edx, T4::engine::a_rgp_whiteImage
			mov     edx, [edx]
			jz      L_73F987
			mov     eax, [esp+30h]
			and     eax, 100000h
			xor     ecx, ecx
			or      eax, ecx
			jz      L_73F987
			mov     edx, T4::engine::a_gfxRenderTargets_dynamicShadowsImage
			mov     edx, [edx]
		L_73F987:
			mov     esi, [ebp+10h]
			test    esi, esi
			mov     [ebx+0FD8h], edx
			jz      L_73F9E8
			mov     ecx, [ebp+0Ch]
			push    esi
			push    ecx
			call    T4::engine::p_R_SetupPassCriticalPixelShaderArgs
			add     esp, 8
			cmp     dword ptr [esp+0Ch], 0
			jz      L_73F9B5
			mov     edx, [ebp+0Ch]
			push    esi
			push    edx
			call    T4::engine::p_R_SetupPassVertexShaderArgs
			add     esp, 8
		L_73F9B5:
			push    esi
			mov     dword ptr [esi+98h], 1
			call    T4::engine::p_R_UpdateVertexDecl
			mov     eax, [esp+14h]
			add     esp, 4
			cmp     eax, [esi+0DCh]
			jz      L_73F9DB
			mov     ecx, esi
			call    T4::engine::p_R_ChangeDepthRange
		L_73F9DB:
			mov     eax, [ebp+0Ch]
			push    esi
			push    eax
			call    T4::engine::p_R_SetupPassPerObjectArgs
			add     esp, 8
		L_73F9E8:
			mov     eax, [edi+0D4h]
			mov     cl, [eax+0Dh]
			test    cl, cl
			mov     [esp+30h], ebx
			mov     [esp+34h], edi
			jz      L_73FA1B
			movzx   edx, byte ptr [eax+0Ch]
			mov     eax, [eax+10h]
			movzx   ecx, cl
			lea     eax, [eax+edx*8]
			push    ecx
			lea     edi, [esp+34h]
			call    T4::engine::p_R_SetPassShaderObjectArguments
			mov     edi, [esp+30h]
			add     esp, 4
		L_73FA1B:
			mov     edx, [ebp+0Ch]
			mov     eax, [esp+14h]
			push    esi
			push    edx
			push    edi
			push    ebx
			push    eax
			mov     eax, [esp+2Ch]
			call    T4::engine::p_R_DrawXModelRigidSurfLit
			add     esp, 14h
			pop     edi
			pop     esi
			pop     ebx
			mov     esp, ebp
			pop     ebp
			ret
		L_73FA3A:
			mov     eax, [edi+0D4h]
			mov     cl, [eax+0Dh]
			test    cl, cl
			mov     [esp+30h], ebx
			mov     [esp+34h], edi
			jz      L_73FA6D
			movzx   edx, byte ptr [eax+0Ch]
			mov     eax, [eax+10h]
			movzx   ecx, cl
			lea     eax, [eax+edx*8]
			push    ecx
			lea     edi, [esp+34h]
			call    T4::engine::p_R_SetPassShaderObjectArguments
			mov     edi, [esp+30h]
			add     esp, 4
		L_73FA6D:
			mov     edx, [esp+14h]
			mov     eax, [esp+18h]
			push    edi
			push    ebx
			push    edx
			call    T4::engine::p_R_DrawXModelRigidSurfCamera
			add     esp, 0Ch
			pop     edi
			pop     esi
			pop     ebx
			mov     esp, ebp
			pop     ebp
			ret
		L_73FA87:
			mov     eax, [edi+0D4h]
			mov     cl, [eax+0Eh]
			test    cl, cl
			mov     [esp+30h], ebx
			mov     [esp+34h], edi
			jz      L_73FAC3
			movzx   edx, byte ptr [eax+0Dh]
			movzx   esi, byte ptr [eax+0Ch]
			mov     eax, [eax+10h]
			add     edx, esi
			lea     edx, [eax+edx*8]
			movzx   eax, cl
			push    edx
			push    eax
			lea     ecx, [esp+38h]
			push    ecx
			call    T4::engine::p_R_SetPassPixelShaderStableArguments
			add     esp, 0Ch
			mov     edx, 1
		L_73FAC3:
			cmp     dword ptr [ebx+1318h], 0
			jz      L_73FB0A
			movss   xmm0, dword ptr [kNegZero]
			subss   xmm0, dword ptr [ebx+0C8Ch]
			add     [ebx+12EEh], dx
			add     [ebx+12F2h], dx
			add     [ebx+12F4h], dx
			movss   dword ptr [ebx+0C8Ch], xmm0
			add     [ebx+1240h], dx
			mov     dword ptr [ebx+1318h], 0
		L_73FB0A:
			push    edi
			mov     [edi+98h], edx
			call    T4::engine::p_R_UpdateVertexDecl
			or      eax, 0FFFFFFFFh
			add     esp, 4
			cmp     [edi+0DCh], eax
			jz      L_73FB63
			xorps   xmm0, xmm0
			fld     dword ptr [kDepthRangeFar]
			movss   xmm1, dword ptr [kDepthRangeFar]
			mov     esi, [edi+90h]
			mov     [edi+0DCh], eax
			push    ecx
			lea     eax, [edi+1104h]
			fstp    dword ptr [esp]
			movss   dword ptr [edi+0E0h], xmm0
			movss   dword ptr [edi+0E4h], xmm1
			call    T4::engine::p_R_HW_SetViewport
			add     esp, 4
		L_73FB63:
			mov     eax, [edi+0D4h]
			mov     cl, [eax+0Dh]
			test    cl, cl
			mov     [esp+30h], ebx
			mov     [esp+34h], edi
			jz      L_73FB96
			movzx   edx, byte ptr [eax+0Ch]
			mov     eax, [eax+10h]
			movzx   ecx, cl
			lea     eax, [eax+edx*8]
			push    ecx
			lea     edi, [esp+34h]
			call    T4::engine::p_R_SetPassShaderObjectArguments
			mov     edi, [esp+30h]
			add     esp, 4
		L_73FB96:
			mov     edx, [esp+14h]
			mov     eax, [esp+18h]
			push    edi
			push    ebx
			push    edx
			push    eax
			call    T4::engine::p_R_DrawXModelRigidSurf
			add     esp, 10h
			pop     edi
			pop     esi
			pop     ebx
			mov     esp, ebp
			pop     ebp
			ret
		}
	}
}

void PatchT4MAM_RigidWetness()
{
	using Detours::X86::DetourFunction;
	DetourFunction(T4M::GetAddress("RB_TessXModelRigid"), (uintptr_t)&T4M::RB_TessXModelRigid, Detours::X86Option::USE_JUMP);
}
