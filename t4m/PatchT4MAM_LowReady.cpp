#include "StdInc.h"
#include "t4_headers.h"
#include "T4.h"
#include "MemoryMgr.h"
#include <safetyhook.hpp>
#include <cstddef>
#include <cstring>

namespace T4M
{
    // sub_41D360 (BG_RegisterWeapon registrar), once per weapon load, eax = WeaponDef*. Fills the fields the .weapon left at
    // zero; iLowReadyInTime == 0 && iLowReadyOutTime == 0 = not authored.
    static void ApplyLowReadyDefaults(WeaponDef* w)
    {
        if (!w) 
            return;

        if (w->iLowReadyInTime == 0 && w->iLowReadyOutTime == 0)
        {
            w->iLowReadyInTime   = 200;
            w->iLowReadyLoopTime = 0;     // 0 = infinite, exit via SetLowReady(0)
            w->iLowReadyOutTime  = 200;
            // offsets/rotations stay at 0 (no pose deviation), anim names stay NULL (sidleAnim fallback at tree build)
        }
    }
}

// Viewmodel anim tree extension, slots 0x25.. of T4M (lowReady, reload ext, anim variants):
//   0x00464A57  capacity 25h -> T4M::VM_SLOT_COUNT (39h)
//   0x00464AE0  mid-hook, adds the slots from WeaponDef
//   0x00469B15  chooser call site, sub_4643A0 -> our wrapper

namespace T4M
{
    // @wrapper — Anim_AddTreeSlot (sub_60C8E0), usercall(name@edi, tree, slot); caller cleans. The cdecl symbol leaves edi
    // stale -> "Could not load xanim <garbage>".
    static void Call_Anim_AddTreeSlot(void* tree, int slot, const char* name)
    {
        static void* fn = (void*)T4M::GetAddress("Anim_AddTreeSlot");  // sub_60C8E0
        __asm
        {
            push    edi             ; preserve callee-saved edi
            push    slot            ; arg_4
            push    tree            ; arg_0
            mov     edi, name       ; ambient name (usercall: edi = name)
            call    fn              ; sub_60C8E0, caller-cleans
            add     esp, 8          ; clean the 2 pushed args
            pop     edi             ; restore edi
        }
    }

    // Mirror sub_464A50's empty-string fallback: empty -> sidleAnim.
    static void RegisterTreeSlot(void* tree, const char* name, const char* fallback, int slot_idx)
    {
        const char* eff = (name && *name) ? name : fallback;
        T4::engine::Anim_RegisterByName(eff, T4::engine::AnimAllocCb);
        Call_Anim_AddTreeSlot(tree, slot_idx, eff);
    }
}

// Chooser hook: replaces the call at 0x00469B15 (the only call site of sub_4643A0).
// Args follow vanilla cdecl: arg_0 = ps-like global ptr, arg_4 = weapon-handle ptr.
extern "C" void __cdecl T4M_ChooserHook_LowReady(playerState_s* ps, void* arg_4)
{
    T4M::ClipHideTags_Apply(ps, (T4::engine::weaponInfo_s*)arg_4);

    // T4M vm-anim codes (lowReady 0x20-0x22, reload ext 0x23) play their own tree slot.
    if (T4M::ViewmodelChooser_CustomSlot(ps, arg_4))
        return;
    if (T4M::AnimVariant_Chooser(ps, arg_4))
        return;

    // Vanilla path: directly call sub_4643A0 (its entry is unpatched, no recursion).
    ((void(__cdecl*)(playerState_s*, void*))T4M::GetAddress("CG_ViewmodelAnim_Chooser"))(ps, arg_4);
}

// Installs all lowReady patches. The pose pulls are in PatchT4MAM_WeaponState.cpp.

void PatchT4MAM_LowReady()
{
    // Post-load defaults hook on BG_RegisterWeapon entry.
    
    static auto weapon_register_hook = safetyhook::create_mid(T4M::GetAddress("BG_RegisterWeapon_hook"),
        [](SafetyHookContext& ctx)
    {
            if (!T4M::WeaponDef_HasT4MFields((WeaponDef*)ctx.eax))
                return;
            T4M::ApplyLowReadyDefaults((WeaponDef*)ctx.eax);
            T4M::Reload_ApplyWeaponDefDefaults((WeaponDef*)ctx.eax);
            T4M::AnimVariants_ApplyWeaponDefDefaults((WeaponDef*)ctx.eax);
        });

    // The RELOAD_START block (lowReady intent or LOWREADY_* state) is at the top of
    // T4M::PM_BeginWeaponReload (PatchT4MAM_Reload.cpp).

    // Viewmodel anim tree: 0x25 -> 0x39 slots (lowReady 0x25-0x27, reload ext 0x28, anim variants 0x29-0x38)
    Memory::VP::Patch<uint8_t>(T4M::GetAddress("viewmodelAnimSlotCapacity_imm_site"), T4M::VM_SLOT_COUNT);
    // Root blend node children 1..0x24 -> 1..0x38: slots past the vanilla root are otherwise
    // orphaned, and playing one leaves the root with no weighted child (bind pose).
    Memory::VP::Patch<uint32_t>(T4M::GetAddress("viewmodelAnimRootChildCount_imm_site"), T4M::VM_SLOT_COUNT - 1);   // mov eax, 24h -> 38h
    // sub_464080 gives the played slot weight 1 and every other slot weight 0 in a loop over
    // slots 1..0x24; a slot past that bound is never weighted in.
    Memory::VP::Patch<uint8_t>(T4M::GetAddress("CG_ViewmodelAnim_SetSlotBlend_slotCount_site"), T4M::VM_SLOT_COUNT);   // cmp esi, 25h -> 39h

    // Relocate dword_8DD5B0 (slot -> WeaponDef time field offset) to add entries for the T4M slots.
    static DWORD* newSlotOffsetTable = (DWORD*)VirtualAlloc(NULL, 0x100, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    
    if (newSlotOffsetTable) 
    {
        memcpy(newSlotOffsetTable, (void*)T4M::GetAddress("viewmodelAnimSlotOffsetTable"), 0x25 * sizeof(DWORD));
        // Entries are the WeaponDef TIME field sub_464080 scales playback to (animLength / time);
        // -1 = natural rate. The loop plays at natural rate: iLowReadyLoopTime is the state
        // duration (0 = infinite), which would freeze the anim.
        newSlotOffsetTable[0x25] = offsetof(WeaponDef, iLowReadyInTime);
        newSlotOffsetTable[0x26] = (DWORD)-1;
        newSlotOffsetTable[0x27] = offsetof(WeaponDef, iLowReadyOutTime);
        newSlotOffsetTable[T4M::VM_SLOT_RELOAD_START_EMPTY] = offsetof(WeaponDef, iReloadStartEmptyTime);   // playback-rate time field
        for (int k = 0; k < T4::engine::WEAPON_ANIM_VARIANT_COUNT; ++k)
            newSlotOffsetTable[T4M::VM_SLOT_VARIANT_BASE + k] = offsetof(WeaponDef, animVariants) + k * sizeof(T4::engine::WeaponAnimVariant) + offsetof(T4::engine::WeaponAnimVariant, rateTime);
        Memory::VP::Patch<DWORD>(T4M::GetAddress("viewmodelAnimSlotOffsetTable_ref_site"), (DWORD)newSlotOffsetTable);
    }
    
    // Tree extend hook (0x00464AE0): registers the T4M slots, an empty name falls back to sidleAnim (reload start: to
    // sreloadStartAnim first).
    
    static auto tree_extend_hook = safetyhook::create_mid(T4M::GetAddress("viewmodelAnim_treeExtend_site"), [](SafetyHookContext& ctx)
    {
            void* tree = (void*)ctx.ebx;
            const WeaponDef* w = *(const WeaponDef**)(ctx.esp + 0x14);

            if (!tree || !w)
                return;

            // Without T4M fields every T4M slot plays the idle.
            if (!T4M::WeaponDef_HasT4MFields(w))
            {
                for (int slot = 0x25; slot < T4M::VM_SLOT_COUNT; ++slot)
                    T4M::RegisterTreeSlot(tree, nullptr, w->sidleAnim, slot);
                return;
            }

            T4M::RegisterTreeSlot(tree, w->slowReadyInAnim,   w->sidleAnim, 0x25);
            T4M::RegisterTreeSlot(tree, w->slowReadyLoopAnim, w->sidleAnim, 0x26);
            T4M::RegisterTreeSlot(tree, w->slowReadyOutAnim,  w->sidleAnim, 0x27);

            const char* startFallback = (w->sreloadStartAnim && *w->sreloadStartAnim) ? w->sreloadStartAnim : w->sidleAnim;
            T4M::RegisterTreeSlot(tree, w->sreloadStartEmptyAnim, startFallback, T4M::VM_SLOT_RELOAD_START_EMPTY);

            for (int k = 0; k < T4::engine::WEAPON_ANIM_VARIANT_COUNT; ++k)
            {
                const T4::engine::WeaponAnimVariant& v = w->animVariants[k];
                T4M::RegisterTreeSlot(tree, v.slot ? v.anim : nullptr, w->sidleAnim, T4M::VM_SLOT_VARIANT_BASE + k);
            }
            T4M::AnimVariants_SetNaturalTimes(const_cast<WeaponDef*>(w), tree);
        });

    // Chooser detour: redirect the unique call site of sub_4643A0 at 0x00469B15.
    
    Detours::X86::DetourFunction(T4M::GetAddress("viewmodelAnimChooser_callsite"), (uintptr_t)&T4M_ChooserHook_LowReady, Detours::X86Option::USE_CALL);
}
