#pragma once

// Filesystem + hunk temp allocator.

namespace T4
{
	namespace engine
	{
		// WaW sub_5DBD20 — sub_5DB630 with thread = 0. Returns the file length, or -1 / -2 on failure.
		WEAK symbol<int(const char* name, int* handleOut)> FS_FOpenFileRead{ "FS_FOpenFileRead" };

		WEAK symbol<int(void* buffer, int len, int handle)> FS_Read{ "FS_Read" };

		// WaW sub_5DB060 — usercall(handle@eax).
		inline void FS_FCloseFile(int handle)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("FS_FCloseFile"));
			__asm
			{
				mov  eax, handle
				call fn
			}
		}

		// WaW sub_5DAC70 — usercall(handle@eax). Documentation only, needs a wrapper to be called.
		// WEAK symbol<int()> FS_FileLength{ "FS_FileLength" };

		// WaW sub_5E4220 — usercall(size@eax). Com_Error(ERR_DROP) when it does not fit, hunk_high_temp already advanced.
		// WEAK symbol<void*()> Hunk_AllocateTempMemoryHigh{ "Hunk_AllocateTempMemoryHigh" };

		WEAK symbol<FsHandleEntry> fs_handles{ "fs_handles" };   // 64 entries, stride 0x11C
		WEAK symbol<int> s_hunkTotal{ "s_hunkTotal" };
		WEAK symbol<int> hunk_high_temp{ "hunk_high_temp" };
		WEAK symbol<int> hunk_low_temp{ "hunk_low_temp" };
		WEAK symbol<dvar_t*> fs_debug{ "fs_debug" };

		// WaW sub_6233E0 — usercall(unz@esi, pos@stack) -> 0, or -0x66 if unz is null. Refreshes unz->curFileInfo and
		// curFileInfoOk; on failure curFileInfo keeps the previous entry's values.
		inline int unzSetOffset(UnzFile* unz, int pos)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("unzSetOffset"));
			int result;
			__asm
			{
				push esi
				push pos
				mov  esi, unz
				call fn
				add  esp, 4
				pop  esi
				mov  result, eax
			}
			return result;
		}

		// WaW sub_6235D0 — usercall(unz@eax).
		inline int unzOpenCurrentFile(UnzFile* unz)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("unzOpenCurrentFile"));
			int result;
			__asm
			{
				mov  eax, unz
				call fn
				mov  result, eax
			}
			return result;
		}
	}
}
