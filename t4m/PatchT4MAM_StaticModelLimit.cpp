// Static models lit per frame 3072 -> 7168 ("Too many visible static models - not drawing static model").
// Every visible model owns a 4x4x4 cube of the $model_lighting volume: 256x256x4 -> 256x512x4, 4096 -> 8192 cubes, 1024 per client
// view kept for dynamic models. 8192 is the ceiling of the 8-bit coordinates written in the static model cache.
// RE: R&D analysis/static_model_lighting_limit_RE.md
#include "StdInc.h"
#include "T4.h"
#include "MemoryMgr.h"

using T4::engine::GfxModelLightingPatch;

namespace
{
	constexpr uint32_t kVanillaEntries = 4096;
	constexpr uint32_t kEntries = 8192;
	constexpr uint32_t kBackEndDataSize = 0x144F00;          // sizeof(GfxBackEndData), two of them
	constexpr uint32_t kPatchListOffset = 0x113128;          // GfxBackEndData::modelLightingPatchList
	constexpr uint32_t kPatchListBytes = kEntries * sizeof(GfxModelLightingPatch);

	static_assert(sizeof(GfxModelLightingPatch) == 0x28, "GfxModelLightingPatch");
	static_assert(offsetof(T4::engine::GfxSmodelLightGlob, entryLimit) == 0xA000, "GfxSmodelLightGlob");

	uint16_t s_freeableHandles[kEntries];
	uint16_t s_smodelIndex[kEntries];
	uint32_t s_usedFrameCount[kEntries];
	bool s_installed;

	struct Site
	{
		const char* key;
		int size;
		uint32_t vanilla;
		uint32_t value;
	};

	uint32_t Read(uintptr_t at, int size)
	{
		uint32_t v = 0;
		memcpy(&v, reinterpret_cast<const void*>(at), size);
		return v;
	}

	// One list per GfxBackEndData, kBackEndDataSize apart: the same displacement serves both.
	BYTE* AllocPatchLists()
	{
		BYTE* block = static_cast<BYTE*>(VirtualAlloc(nullptr, kBackEndDataSize + kPatchListBytes, MEM_RESERVE, PAGE_READWRITE));
		if (!block || !VirtualAlloc(block, kPatchListBytes, MEM_COMMIT, PAGE_READWRITE)
			|| !VirtualAlloc(block + kBackEndDataSize, kPatchListBytes, MEM_COMMIT, PAGE_READWRITE))
			return nullptr;
		return block;
	}
}

namespace T4M
{
	// @new — `smodel_info`
	void StaticModelLimit_Info_f()
	{
		const T4::engine::GfxSmodelLightGlob* glob = T4::engine::smodelLightGlob;
		const uint32_t* used = s_installed ? s_usedFrameCount : glob->usedFrameCount;
		uint32_t lastFrame = 0;
		for (uint32_t i = 0; i < glob->assignedCount; ++i)
			lastFrame += glob->frameCount - used[i] <= 1;
		T4::engine::Com_Printf(0, "[T4M] static models lit: %u this frame, %u held (4 frames), limit %u (%s)\n", lastFrame,
		                       glob->assignedCount - glob->freeableCount, glob->entryLimit, s_installed ? "raised" : "vanilla");
	}
}

void PatchT4MAM_StaticModelLimit()
{
	const T4::engine::GfxSmodelLightGlob* glob = T4::engine::smodelLightGlob;
	const uint32_t freeable = reinterpret_cast<uint32_t>(glob->freeableHandles), newFreeable = reinterpret_cast<uint32_t>(s_freeableHandles);
	const uint32_t index = reinterpret_cast<uint32_t>(glob->smodelIndex), newIndex = reinterpret_cast<uint32_t>(s_smodelIndex);
	const uint32_t used = reinterpret_cast<uint32_t>(glob->usedFrameCount), newUsed = reinterpret_cast<uint32_t>(s_usedFrameCount);

	BYTE* lists = AllocPatchLists();
	if (!lists)
		return;
	const BYTE* backEndData = T4::engine::s_backEndData;
	const uint32_t newPatchList = reinterpret_cast<uint32_t>(lists) - reinterpret_cast<uint32_t>(backEndData);

	const Site sites[] =
	{
		// R_InitModelLightingGlobals (sub_72D800): least number of static entries
		{ "smodelLight_limit_72D838", 4, 0x800, 0x1000 },
		{ "smodelLight_limit_72D850", 4, 0x800, 0x1000 },
		// R_AllocStaticModelLighting (sub_72D140), R_ToggleModelLightingFrame (sub_72D460), R_ResetModelLighting (sub_72D980)
		{ "smodelLight_freeable_72D1AC", 4, freeable, newFreeable },
		{ "smodelLight_freeable_72D4FF", 4, freeable, newFreeable },
		{ "smodelLight_index_72D1C3", 4, index, newIndex },
		{ "smodelLight_index_72D1FB", 4, index, newIndex },
		{ "smodelLight_index_72DA04", 4, index, newIndex },
		{ "smodelLight_used_72D164", 4, used, newUsed },
		{ "smodelLight_used_72D1B9", 4, used, newUsed },
		{ "smodelLight_used_72D21D", 4, used, newUsed },
		{ "smodelLight_used_72D4E9", 4, used, newUsed },
		// R_BackEndDataAllocAndClearModelLightingPatch (sub_72D060) and its reader (sub_6FBD70)
		{ "lightingPatch_limit_72D079", 4, kVanillaEntries, kEntries },
		{ "lightingPatch_list_72D094", 4, kPatchListOffset, newPatchList },
		{ "lightingPatch_list_6FBDB8", 4, kPatchListOffset, newPatchList },
		// R_GetPackedStaticModelLightingCoords (sub_711640): y = (i >> 4 & ~3) + 2 over 256 -> (i >> 5 & ~1) + 1, same point over 512
		{ "smodelCoords_shr_71167A", 1, 0x04, 0x05 },        // shr ebx, 4
		{ "smodelCoords_and_71167D", 1, 0xFC, 0xFE },        // and bl, 0FCh
		{ "smodelCoords_add_71168D", 2, 0xC002, 0x0104 },    // add al, al (al = 256 / imageHeight = 0) -> add al, 1
	};

	for (const Site& s : sites)
	{
		const uintptr_t at = T4M::GetAddress(s.key);
		if (!at || Read(at, s.size) != s.vanilla)
		{
			VirtualFree(lists, 0, MEM_RELEASE);
			return;     // all or nothing: a raised limit over one vanilla array overruns it
		}
	}
	for (const Site& s : sites)
	{
		const uintptr_t at = T4M::GetAddress(s.key);
		if (s.size == 1)
			Memory::VP::Patch<uint8_t>(at, static_cast<uint8_t>(s.value));
		else if (s.size == 2)
			Memory::VP::Patch<uint16_t>(at, static_cast<uint16_t>(s.value));
		else
			Memory::VP::Patch<uint32_t>(at, s.value);
	}
	s_installed = true;
}
