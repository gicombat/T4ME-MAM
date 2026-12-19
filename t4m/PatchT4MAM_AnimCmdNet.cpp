// Coop: the XAnim command netfields (off_836A90) carry animIndex / rootAnimIndex on 11 bits (2048 tree nodes), but
// Historical's generic_human uses ~2900. The server writer (sub_67AC40) and the client reader (sub_64BE60) both take the
// width from this table.
#include "StdInc.h"
#include "T4.h"
#include "MemoryMgr.h"

namespace
{
	constexpr int32_t kVanillaAnimIndexBits = 11;
	constexpr int32_t kAnimIndexBits = 13;     // 8192 tree nodes

	const char* const kAnimIndexFields[] = { "animCmdField_animIndex_bits", "animCmdField_rootAnimIndex_bits" };
}

void PatchT4MAM_AnimCmdNet()
{
	for (const char* key : kAnimIndexFields)   // both verified before either is written
	{
		const uintptr_t va = T4M::GetAddress(key);
		if (!va || *reinterpret_cast<const int32_t*>(va) != kVanillaAnimIndexBits)
			return;
	}
	for (const char* key : kAnimIndexFields)
		Memory::VP::Patch<int32_t>(T4M::GetAddress(key), kAnimIndexBits);
}
