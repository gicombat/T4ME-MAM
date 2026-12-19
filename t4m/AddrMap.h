// ==========================================================
// T4M project
//
// Component: clientdll
// Purpose: Resolves a logical name to its virtual address in the detected exe variant.
//          Data: Resource\addr_mapping.csv, embedded in the DLL as resource IDR_ADDR_CSV.
//
//   default   = LanFixed / SteamDefault (eng SP)
//   defaultMP = SteamDefaultMP          (eng MP)
//   ger       = SteamGer                (ger SP)
//   gerMP     = SteamGerMP              (ger MP)
// ==========================================================
#pragma once

#include <cstdint>
#include <string>

namespace T4M
{
	// First dword of .text (read at 0x00401000) identifies the build.
	enum ExeVariant : unsigned int
	{
		Unknown = 0,
		SteamDefault = 0x9EF490B8,   // *(DWORD*)0x401000 == 0x9EF490B8
		LanFixed = 0x83EC8B55,   // *(DWORD*)0x401000 == 0x83EC8B55
		SteamGer = 0xFA90BF6E,   // *(DWORD*)0x401000 == 0xFA90BF6E
		// MP
		SteamDefaultMP = 0x7FE5ED21,
		SteamGerMP = 0x0B18AD1F
	};

	// Reads/classifies the signature dword. Result is cached after the first call.
	bool IsGermanVersion();
	bool IsSteamVersion();
	bool IsMpVersion();
	void SetExeVariant(unsigned int);
	ExeVariant CurrentExeVariant();
	const char* ExeVariantName(ExeVariant v);

	// True when the host process is a WaW mod tool (sp_tool.exe / mp_tool.exe), not the game.
	// T4M stays inert there (checked first in DllMain).
	bool IsModToolProcess();

	// Loads the embedded CSV, no-op once loaded unless force. Returns the row count, 0 on failure.
	// Safe at DLL init (diagnostics go to OutputDebugString).
	size_t AddrMap_Load(bool force = false);

	// VA of a logical name for the current exe variant, 0 if unknown. Lazy-loads on first use.
	// Fallbacks: SteamGer -> 'default', SteamGerMP -> 'defaultMP' (never SP).
	uintptr_t GetAddress(const char* name);
	inline uintptr_t GetAddress(const std::string& name) { return GetAddress(name.c_str()); }

	// Typed convenience:  auto Com_Printf = T4M::addr_as<Com_Printf_t>("Com_Printf");
	template <class T>
	inline T addr_as(const char* name) { return reinterpret_cast<T>(GetAddress(name)); }

	// Diagnostics / introspection.
	bool        AddrMap_Has(const char* name);
	size_t      AddrMap_Count();
	size_t      AddrMap_UnresolvedGerCount(); // rows with an empty 'ger' (matters on ger)
	const char* AddrMap_LoadedPath();         // source actually loaded ("" if none / not yet loaded)

	// One CSV row, as seen by AddrMap_ForEach. `used`: GetAddress resolved the key at least once this run.
	struct AddrMapRow
	{
		const char* name;
		bool used;
		bool hasDef, hasDefMP, hasGer, hasGerMP;
	};
	typedef void (*AddrMapRowFn)(const AddrMapRow& row, void* ctx);

	// Walks every row. Does not print — callers own the output, because this
	// file is also used during DLL init where the console does not exist yet.
	void AddrMap_ForEach(AddrMapRowFn cb, void* ctx);
}
