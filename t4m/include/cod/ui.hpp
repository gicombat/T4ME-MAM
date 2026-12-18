#pragma once

namespace T4
{
	namespace engine
	{
		// sub_5CEF30 — CoD4 ui_gameinfo_mp.cpp UI_ParseInfos. Returns the number of infos parsed.
		WEAK symbol<int(const char* buf, int max, char** infos)> UI_ParseInfos{ "UI_ParseInfos" };

		// sub_5CF410 — reads <fs_game>/mod.arena. DETOURED — see T4M::UI_LoadModArena (PatchT4MAM_ModArena.cpp).

		// WaW sub_5D6BD0 — usercall(menu@eax, localClientNum@edi) -> eax.
		inline int UI_SetActiveMenu(int localClientNum, int menu)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("UI_SetActiveMenu"));
			int result;
			__asm
			{
				mov  eax, menu
				mov  edi, localClientNum
				call fn
				mov  result, eax
			}
			return result;
		}
	}
}
