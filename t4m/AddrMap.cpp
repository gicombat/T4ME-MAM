// ==========================================================
// T4M project
//
// Component: clientdll
// Purpose: Runtime address mapping reader (see AddrMap.h).
// ==========================================================
#include "StdInc.h"
#include "AddrMap.h"

#include <cstdlib>
#include <cstdio>
#include <sstream>
#include <unordered_map>
#include <unordered_set>
#include <string>

namespace T4M
{
	// ---- exe signatures (first dword of .text @ 0x00401000) --------------
	// Valid only before PatchT4_SteamDRM decrypts .text (ENG and GER both read kSigSteamEng afterwards): the GER
	// decision comes from environment::exeVariant(), never from a late read here.
	static constexpr uintptr_t kSigAddr      = 0x00401000;
	static constexpr DWORD     kSigLanFixed  = 0x9EF490B8;
	static constexpr DWORD     kSigSteamEng  = 0x83EC8B55;
	static constexpr DWORD     kSigSteamGer  = 0xFA90BF6E;

	struct AddrEntry
	{
		uintptr_t def    = 0;   // 'default'   column (eng / LanFixed SP VA)
		uintptr_t defMP  = 0;   // 'defaultMP' column (eng MP VA)
		uintptr_t ger    = 0;   // 'ger'       column (ger SP VA)
		uintptr_t gerMP  = 0;   // 'gerMP'     column (ger MP VA)
		bool      hasDef   = false;
		bool      hasDefMP = false;
		bool      hasGer   = false;
		bool      hasGerMP = false;
		bool      used     = false;   // set by GetAddress — see AddrMap_ForEach (P3)
	};

	// Function-local static: symbol<> may resolve before this TU's globals are constructed.
	static std::unordered_map<std::string, AddrEntry>& Map()
	{
		static std::unordered_map<std::string, AddrEntry> m;
		return m;
	}
	static bool        g_loaded   = false;
	static ExeVariant  g_variant  = ExeVariant::Unknown;
	static bool        g_variantResolved = false;
	static size_t      g_unresolvedGer = 0;

	static void Dbg(const char* msg)
	{
		// init-safe logging only (no engine calls during Sys_RunInit / PatchT4_*).
		OutputDebugStringA(msg);
	}

	void SetExeVariant(unsigned int newVariant)
	{
		g_variant = static_cast<T4M::ExeVariant>(newVariant);
		g_variantResolved = true;
	}

	ExeVariant CurrentExeVariant()
	{
		if (!g_variantResolved)
		{
			//MessageBoxA(NULL, "ERROR WHEN RETRIEVENING EXE VARIANT, IT WAS NOT INITIALIZED", "ERROR", 0);
			return Unknown;
		}
		return g_variant;
	}

	bool IsGermanVersion()
	{
		return (CurrentExeVariant() == SteamGer ||
				CurrentExeVariant() == SteamGerMP);
	}

	bool IsSteamVersion()
	{
		return (CurrentExeVariant() == SteamGer		  || 
				CurrentExeVariant() == SteamDefault	  || 
				CurrentExeVariant() == SteamDefaultMP || 
				CurrentExeVariant() == SteamGerMP);
	}

	bool IsMpVersion()
	{
		if (T4M::CurrentExeVariant() == T4M::ExeVariant::LanFixed)
		{
			if (*(DWORD*)0x881CAC == 0x62616E55) // MP identifier "Unab" character string
			{
				return true;
			}
		}
		else if (T4M::CurrentExeVariant() == SteamDefaultMP || T4M::CurrentExeVariant() == SteamGerMP)
		{
			return true;
		}

		return false;
	}

	const char* ExeVariantName(ExeVariant v)
	{
		switch (v)
		{
			case ExeVariant::LanFixed: 
				return "LanFixed";
			case ExeVariant::SteamDefault: 
				return "SteamDefault";
			case ExeVariant::SteamGer: 
				return "SteamGer";
			case ExeVariant::SteamDefaultMP:
				return "SteamDefaultMP";
			case ExeVariant::SteamGerMP:
				return "SteamGerMP";
			default:                   
				return "Unknown";
		}
	}

	// True when the host process is a WaW mod tool (sp_tool.exe / mp_tool.exe) rather
	// than the game. These load the DLL but must not trigger T4M (no patches, no UI).
	bool IsModToolProcess()
	{
		char exePath[MAX_PATH] = {};
		GetModuleFileNameA(nullptr, exePath, MAX_PATH);
		const char* exeName = strrchr(exePath, '\\');
		exeName = exeName ? exeName + 1 : exePath;
		static const char* const kModTools[] = { "sp_tool.exe", "mp_tool.exe" };
		for (const char* tool : kModTools)
			if (_stricmp(exeName, tool) == 0)
				return true;
		return false;
	}

	// ---- helpers ---------------------------------------------------------
	static inline void Trim(std::string& s)
	{
		const char* ws = " \t\r\n";
		const size_t a = s.find_first_not_of(ws);
		if (a == std::string::npos) { s.clear(); return; }
		const size_t b = s.find_last_not_of(ws);
		s = s.substr(a, b - a + 1);
	}

	static uintptr_t ParseHex(const std::string& s)
	{
		if (s.empty())
			return 0;
		return static_cast<uintptr_t>(std::strtoull(s.c_str(), nullptr, 16)); // tolerates "0x" prefix
	}

	// "-1" = address not known yet, same as an empty cell (strtoull would yield 0xFFFFFFFF).
	static inline bool IsUnresolvedCell(const std::string& s)
	{
		return s.empty() || s == "-1";
	}

	// Parse the CSV text (embedded resource contents) into Map().
	static bool ParseBuffer(const std::string& text)
	{
		Map().clear();
		g_unresolvedGer = 0;

		std::istringstream f(text);
		std::string line;
		while (std::getline(f, line))
		{
			Trim(line);
			if (line.empty() || line[0] == '#')
				continue;

			// split into at most 5 comma fields: name,default,defaultMP,ger,gerMP
			std::string fields[5];
			size_t fi = 0, start = 0;
			for (size_t i = 0; i <= line.size() && fi < 5; ++i)
			{
				if (i == line.size() || line[i] == ',')
				{
					fields[fi++] = line.substr(start, i - start);
					start = i + 1;
				}
			}
			std::string name  = fields[0]; Trim(name);
			std::string def   = fields[1]; Trim(def);
			std::string defMP = fields[2]; Trim(defMP);
			std::string ger   = fields[3]; Trim(ger);
			std::string gerMP = fields[4]; Trim(gerMP);

			// skip header row
			if (name == "name" && def == "default")
				continue;
			if (name.empty())
				continue;

			AddrEntry e;
			e.hasDef   = !IsUnresolvedCell(def);   e.def   = e.hasDef   ? ParseHex(def)   : 0;
			e.hasDefMP = !IsUnresolvedCell(defMP); e.defMP = e.hasDefMP ? ParseHex(defMP) : 0;
			e.hasGer   = !IsUnresolvedCell(ger);   e.ger   = e.hasGer   ? ParseHex(ger)   : 0;
			e.hasGerMP = !IsUnresolvedCell(gerMP); e.gerMP = e.hasGerMP ? ParseHex(gerMP) : 0;
			if (!e.hasGer)
				++g_unresolvedGer;

			Map()[name] = e;
		}

		return !Map().empty();
	}

	size_t AddrMap_Load(bool force)
	{
		if (g_loaded && !force)
			return Map().size();

		g_loaded = true; // mark attempted so we don't re-hit the resource on every GetAddress()

		const std::string csv = GetBinaryResource(IDR_ADDR_CSV);
		const bool ok = !csv.empty() && ParseBuffer(csv);
		if (!ok)
		{
			Dbg("[T4M AddrMap] FAILED to load embedded addr_mapping.csv (IDR_ADDR_CSV)\n");
			return 0;
		}

		char msg[256];
		_snprintf_s(msg, sizeof(msg), _TRUNCATE,
		            "[T4M AddrMap] loaded %zu rows from embedded IDR_ADDR_CSV (variant=%s, unresolved-ger=%zu)\n",
		            Map().size(), ExeVariantName(CurrentExeVariant()), g_unresolvedGer);
		Dbg(msg);
		return Map().size();
	}

	// Reports, once per name + variant, an address missing for the running exe (unknown name, empty column or 0).
	// MessageBox so it shows without a debugger.
	static void WarnMissingAddress(const char* name, const char* detail)
	{
		static std::unordered_set<std::string> warned;
		const std::string key = std::string(name ? name : "(null)") + "@" + ExeVariantName(CurrentExeVariant());
		if (!warned.insert(key).second)
			return; // already warned for this name on this variant

		char msg[512];
		_snprintf_s(msg, sizeof(msg), _TRUNCATE,
		            "[T4M AddrMap] address not present\n  name    = %s\n  variant = %s\n  %s",
		            name ? name : "(null)", ExeVariantName(CurrentExeVariant()), detail);
		Dbg(msg);
		MessageBoxA(NULL, msg, "T4M AddrMap - missing address", MB_OK | MB_ICONWARNING);
	}

	uintptr_t GetAddress(const char* name)
	{
		if (CurrentExeVariant() == Unknown)
		{
			char msg[512];
			_snprintf_s(msg, sizeof(msg), _TRUNCATE,
				"Attempt to retrieve an address before setting EXE VARIANT for name  = %s",
				name ? name : "(null)");
			MessageBoxA(NULL, msg, "ERROR", MB_OK | MB_ICONWARNING);
			return NULL;
		}

		if (!g_loaded)
			AddrMap_Load();

		auto it = Map().find(name);
		if (it == Map().end())
		{
			WarnMissingAddress(name, "name is not in addr_mapping.csv");
			return 0;
		}

		AddrEntry& e = it->second;
		e.used = true;   // P3: distinguishes live keys from dead CSV rows

		// Pick the column for the running exe variant. Fallbacks never silently
		// return a cross-layout VA: an MP variant never falls back to an SP column.
		uintptr_t va = 0;
		switch (CurrentExeVariant())
		{
			case ExeVariant::SteamGer:
				if (e.hasGer)
					va = e.ger;
				else
				{
					WarnMissingAddress(name, "no 'ger' value in CSV (falling back to default eng VA)");
					va = e.def; // best effort: code VAs differ between the two exes
				}
				break;

			case ExeVariant::SteamDefaultMP:
				if (e.hasDefMP)
					va = e.defMP;
				else
					WarnMissingAddress(name, "no 'defaultMP' value in CSV (MP layout != SP, no fallback)");
				break;

			case ExeVariant::SteamGerMP:
				if (e.hasGerMP)
					va = e.gerMP;
				else if (e.hasDefMP)
				{
					WarnMissingAddress(name, "no 'gerMP' value in CSV (falling back to defaultMP)");
					va = e.defMP;
				}
				else
					WarnMissingAddress(name, "no 'gerMP'/'defaultMP' value in CSV (no fallback)");
				break;

			case ExeVariant::LanFixed:
			case ExeVariant::SteamDefault:
			default:
				va = e.def;
				break;
		}

		if (va == 0)
			WarnMissingAddress(name, "resolved address is 0 (CSV column empty for this variant)");

		return va;
	}

	bool AddrMap_Has(const char* name)
	{
		if (!g_loaded)
			AddrMap_Load();

		return Map().find(name) != Map().end();
	}

	size_t AddrMap_Count()              
	{ 
		if (!g_loaded) 
			AddrMap_Load(); 

		return Map().size(); 
	}

	size_t AddrMap_UnresolvedGerCount() 
	{ 
		if (!g_loaded)
			AddrMap_Load(); 

		return g_unresolvedGer; 
	}

	const char* AddrMap_LoadedPath()
	{
		return g_loaded ? "embedded:IDR_ADDR_CSV" : "";
	}

	// Walks every row (dead keys, placeholder columns). No printing here: callable during DLL init.
	void AddrMap_ForEach(AddrMapRowFn cb, void* ctx)
	{
		if (!g_loaded)
			AddrMap_Load();

		for (const auto& kv : Map())
		{
			AddrMapRow row;
			row.name     = kv.first.c_str();
			row.used     = kv.second.used;
			row.hasDef   = kv.second.hasDef;
			row.hasDefMP = kv.second.hasDefMP;
			row.hasGer   = kv.second.hasGer;
			row.hasGerMP = kv.second.hasGerMP;
			cb(row, ctx);
		}
	}
}
