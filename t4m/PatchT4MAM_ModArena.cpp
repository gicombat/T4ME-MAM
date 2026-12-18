// mod.arena (coop map list of a mod): vanilla sub_5CF410 reads it into a 0x404-byte stack buffer, refuses
// files >= 0x400 bytes and never NUL-terminates it. R&D memory/waw-mod-arena-1024-limit.md
#include "StdInc.h"
#include "T4.h"
#include <vector>

namespace T4M
{
	// @modified — sub_5CF410. Buffer sized to the file, NUL-terminated, no size cap (UI_ParseInfos already
	// takes the unbounded coopmaps.arena rawfile). Vanilla inlines FS_FOpenFileRead.
	extern "C" bool UI_LoadModArena()
	{
		int f;
		const int len = T4::engine::FS_FOpenFileRead("mod.arena", &f);
		if (!f)
		{
			T4::engine::Com_PrintWarning(13, "Customezied arena file not found: %s\n", "mod.arena");
			return false;
		}

		std::vector<char> buffer(len + 1);
		T4::engine::FS_Read(buffer.data(), len, f);
		buffer[len] = 0;
		T4::engine::FS_FCloseFile(f);

		const int numArenas = *T4::engine::ui_numArenas;
		*T4::engine::ui_numArenas = T4::engine::UI_ParseInfos(buffer.data(), 128 - numArenas,
		                                                      &T4::engine::ui_arenaInfos[numArenas]);
		return true;
	}
}

void PatchT4MAM_ModArena()
{
	Detours::X86::DetourFunction(T4M::GetAddress("UI_LoadModArena"),
	                             reinterpret_cast<uintptr_t>(&T4M::UI_LoadModArena),
	                             Detours::X86Option::USE_JUMP);
}
