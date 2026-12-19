// ==========================================================
// T4M project
//
// Component: clientdll
// Purpose: Fix the shared-master race in the .iwd branch of FS_FOpenFileReadForThread (sub_5DB630).
//
// Vanilla seeks and parses the central directory on the pak's shared master unzFile, then copies the result into the
// caller's handle. Two threads opening from the same pak move each other's FILE*: the parse fails, nobody tests
// curFileInfoOk, and the previous entry's size is returned (corrupted reads, "failed on N bytes" drops, or a .gsc
// memoized as missing when bit 31 is set).
//
// Here the seek and the parse run on our own handle (private FILE* from unzReOpen). The rest is verbatim.
// ==========================================================

#include "StdInc.h"
#include "T4.h"
#include "Hooking.h"
#include <stdio.h>

using namespace T4::engine;

namespace
{
	// Re-seeks before giving up. Without contention, a repeated failure means an unreadable central directory.
	const int kSeekAttempts = 3;
}

// @modified — pak branch of sub_5DB630, 0x005DBA62 … 0x005DBB54. Only called by the naked trampoline below.
extern "C" int __cdecl T4_Reconstructed_FS_OpenPakEntry(
	void* pak, const int* pakEntry, int* handleOut, int thread, const char* localName)
{
	const int handle = *handleOut;
	FsHandleEntry* fh = &fs_handles[handle];

	// Vanilla: strncpy into fsh[h].name, 0xFF bytes, then force-terminate.
	strncpy(fh->name, localName, 0xFF);
	fh->name[0xFF] = '\0';

	fh->pak = pak;

	UnzFile* unz = (UnzFile*)fh->file;
	const int pos = pakEntry[0];

	// ── the fix: seek and parse on our own handle, not on pak->master ────────
	int attempt = 0;
	for (;;)
	{
		unzSetOffset(unz, pos);
		if (unz->curFileInfoOk != 0)
			break;

		if (++attempt >= kSeekAttempts)
		{
			// Never fall through with an unparsed curFileInfo: the caller would get the previous entry's size.
			Com_Error(ERR_DROP, "FS_FOpenFileRead: unreadable archive entry for '%s'", localName);
			return -1;
		}
	}

	unzOpenCurrentFile(unz);

	fh->posInCentralDir = pos;

	if ((*fs_debug)->current.integer && thread == 0)
		Com_Printf(10, "FS_FOpenFileRead: %s (found in '%s')\n", localName, pak);

	return (int)unz->curFileInfo.uncompressedSize;
}

// @wrapper — entered by a JMP over the block's first instruction, owns its exit. esp = E-0x320 (E = esp at the entry of
// sub_5DB630): pak@edi, central-directory entry@ebx, path at esp+0x20, args at esp+0x324 (name), +0x328 (&handle),
// +0x32C (thread). Epilogue = 0x005DBB4A … 0x005DBB54.
__declspec(naked) void FS_OpenPakEntry_Trampoline()
{
	__asm
	{
		lea  eax, [esp + 0x20]        // localName
		mov  ecx, [esp + 0x32C]       // thread
		mov  edx, [esp + 0x328]       // &handle

		push eax
		push ecx
		push edx
		push ebx                      // pakEntry
		push edi                      // pak
		call T4_Reconstructed_FS_OpenPakEntry
		add  esp, 20

		pop  edi
		pop  esi
		pop  ebp
		pop  ebx
		add  esp, 0x310
		ret
	}
}

void PatchT4MAM_FsPakOpen()
{
	// USE_JUMP: the trampoline runs the block to its ret. The overwritten instruction (7 bytes) is its only entry point.
	Detours::X86::DetourFunction(T4M::GetAddress("FS_OpenPakEntry_site"),
		(uintptr_t)&FS_OpenPakEntry_Trampoline, Detours::X86Option::USE_JUMP);
}
