// Use radius of trigger_use / weapons / usable entities: sub_561540 offers one when the eye is within 72 of its centre,
// read from dword_83DAA8, a constant shared by ~15 functions. Its operand points at trigger_useRadius instead (default 72 =
// vanilla; CoD3 used 100). R&D memory/waw-trigger-use-72-radius.md
#include "StdInc.h"
#include "T4.h"
#include "MemoryMgr.h"

// @modified
void PatchT4MAM_UseRadius()
{
	if (!trigger_useRadius)
		return;
	// movss xmm0, ds:dword_83DAA8 (F3 0F 10 05 imm32)
	Memory::VP::Patch<void*>(T4M::GetAddress("useRadius_operand_56199E") + 4, &trigger_useRadius->current.value);
}
