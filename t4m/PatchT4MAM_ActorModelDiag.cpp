// Actor_Think (0x4B6450) deletes an AI that has no server DObj: "^3Deleting AI without a model."
// The expected model is only known to the aitype -> character scripts.
// Observation only: re-reads those scripts and prints what they ask for.
#include "StdInc.h"
#include <safetyhook.hpp>
#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>
#include <vector>

namespace
{
	constexpr size_t npos = std::string_view::npos;

	struct ScriptScan
	{
		std::vector<std::string> read;
		std::vector<std::string> missing;
		std::vector<std::string> models;
		std::vector<std::string> expressions;   // setModel arguments that are neither a literal nor an alias
	};

	bool Contains(const std::vector<std::string>& list, const std::string& value)
	{
		return std::find(list.begin(), list.end(), value) != list.end();
	}

	void AddUnique(std::vector<std::string>& list, const std::string& value)
	{
		if (!Contains(list, value))
			list.push_back(value);
	}

	size_t FindNoCase(std::string_view text, std::string_view lowerNeedle, size_t from = 0)
	{
		if (from >= text.size())
			return npos;
		const auto it = std::search(text.begin() + from, text.end(), lowerNeedle.begin(), lowerNeedle.end(),
			[](char a, char b) { return std::tolower((unsigned char)a) == b; });
		return it == text.end() ? npos : (size_t)(it - text.begin());
	}

	bool IsPathChar(char c)
	{
		return std::isalnum((unsigned char)c) || c == '_' || c == '\\';
	}

	// Same order as Scr_ReadFile (0x68AFA0): file system first under fs_game or developer, then the fastfile.
	bool ReadScriptText(const std::string& file, std::string& text)
	{
		if ((*T4::engine::fs_game)->current.string[0] || (*T4::engine::developer)->current.enabled)
		{
			int handle = 0;
			const int len = T4::engine::FS_FOpenFileRead(file.c_str(), &handle);
			if (len >= 0 && handle)
			{
				text.resize(len);
				T4::engine::FS_Read(text.data(), len, handle);
				T4::engine::FS_FCloseFile(handle);
				return true;
			}
		}

		T4M::DB_ReaderAcquire();
		const T4::engine::XAssetEntry* entry = T4_Reconstructed::DB_FindXAssetByName(T4::engine::ASSET_TYPE_RAWFILE, file.c_str());
		const bool found = entry && entry->zoneIndex && entry->asset.header.rawfile;
		if (found)
			text = entry->asset.header.rawfile->buffer;
		T4M::DB_ReaderRelease();
		return found;
	}

	std::string WithoutComments(const std::string& src)
	{
		std::string out;
		out.reserve(src.size());
		bool inString = false;
		for (size_t i = 0; i < src.size(); ++i)
		{
			if (inString)
			{
				out += src[i];
				if (src[i] == '\\' && i + 1 < src.size())
					out += src[++i];
				else if (src[i] == '"')
					inString = false;
			}
			else if (src.compare(i, 2, "//") == 0)
			{
				i = src.find('\n', i);
				if (i == std::string::npos)
					break;
				out += '\n';
			}
			else if (src.compare(i, 2, "/*") == 0)
			{
				i = src.find("*/", i + 2);
				if (i == std::string::npos)
					break;
				++i;
			}
			else
			{
				inString = src[i] == '"';
				out += src[i];
			}
		}
		return out;
	}

	// Function definitions start at column 0, unlike the "foo\bar::main()" calls.
	std::string_view MainBody(std::string_view code)
	{
		for (size_t p = 0; (p = FindNoCase(code, "main", p)) != npos; p += 4)
		{
			if (p && code[p - 1] != '\n')
				continue;
			const size_t paren = code.find_first_not_of(" \t", p + 4);
			if (paren == npos || code[paren] != '(')
				continue;
			const size_t open = code.find('{', paren);
			if (open == npos)
				return {};
			int depth = 0;
			for (size_t i = open; i < code.size(); ++i)
			{
				if (code[i] == '{')
					++depth;
				else if (code[i] == '}' && --depth == 0)
					return code.substr(open + 1, i - open - 1);
			}
			return code.substr(open + 1);
		}
		return {};
	}

	bool LoadScript(const std::string& file, ScriptScan& scan, std::string& code)
	{
		std::string text;
		if (!ReadScriptText(file, text))
		{
			AddUnique(scan.missing, file);
			return false;
		}
		AddUnique(scan.read, file);
		code = WithoutComments(text);
		return true;
	}

	std::string ScriptFile(std::string_view gscPath)
	{
		std::string file(gscPath);
		std::replace(file.begin(), file.end(), '\\', '/');
		return file + ".gsc";
	}

	void ScanAlias(const std::string& file, ScriptScan& scan)
	{
		std::string code;
		if (!LoadScript(file, scan, code))
			return;
		const std::string_view body = MainBody(code);
		size_t open = body.find('"');
		while (open != npos)
		{
			const size_t close = body.find('"', open + 1);
			if (close == npos)
				break;
			AddUnique(scan.models, std::string(body.substr(open + 1, close - open - 1)));
			open = body.find('"', close + 1);
		}
	}

	void ScanScript(const std::string& file, ScriptScan& scan)
	{
		if (Contains(scan.read, file) || Contains(scan.missing, file))
			return;
		std::string code;
		if (!LoadScript(file, scan, code))
			return;
		const std::string_view body = MainBody(code);

		// setModel("x") / setModelFromArray(xmodelalias\y::main())
		for (size_t p = 0; (p = FindNoCase(body, "setmodel", p)) != npos; p += 8)
		{
			const size_t paren = body.find('(', p);
			const size_t end = body.find(';', p);
			if (paren == npos || end == npos || paren > end)
				continue;
			const std::string_view arg = body.substr(paren + 1, end - paren - 1);
			const size_t quote = arg.find('"');
			const size_t alias = FindNoCase(arg, "xmodelalias\\");
			if (quote != npos)
			{
				const size_t close = arg.find('"', quote + 1);
				if (close != npos)
					AddUnique(scan.models, std::string(arg.substr(quote + 1, close - quote - 1)));
			}
			else if (alias != npos)
			{
				size_t stop = alias;
				while (stop < arg.size() && IsPathChar(arg[stop]))
					++stop;
				ScanAlias(ScriptFile(arg.substr(alias, stop - alias)), scan);
			}
			else
			{
				AddUnique(scan.expressions, std::string(arg));
			}
		}

		// character\foo::main()
		for (size_t p = 0; (p = FindNoCase(body, "::main", p)) != npos; p += 6)
		{
			size_t start = p;
			while (start && IsPathChar(body[start - 1]))
				--start;
			const std::string_view callee = body.substr(start, p - start);
			if (!callee.empty() && FindNoCase(callee, "xmodelalias\\") != 0)
				ScanScript(ScriptFile(callee), scan);
		}
	}

	bool IsPrecached(const std::string& model)
	{
		const unsigned int id = T4::engine::SL_FindLowercaseString(model.c_str(), T4::engine::SCRIPTINSTANCE_SERVER);
		if (!id)
			return false;
		for (int i = 1; i < g_maxModels; ++i)
		{
			if (g_modelHashTbl[i] == id)
				return true;
		}
		return false;
	}

	bool IsXModelLoaded(const std::string& model)
	{
		T4M::DB_ReaderAcquire();
		const T4::engine::XAssetEntry* entry = T4_Reconstructed::DB_FindXAssetByName(T4::engine::ASSET_TYPE_XMODEL, model.c_str());
		const bool loaded = entry && entry->zoneIndex;
		T4M::DB_ReaderRelease();
		return loaded;
	}

	const char* ScrString(unsigned int id, const char* fallback)
	{
		return id ? T4::engine::SL_ConvertToString(id, T4::engine::SCRIPTINSTANCE_SERVER) : fallback;
	}

	void ReportAiWithoutModel(const T4::engine::gentity_s* self)
	{
		const int channel = T4::engine::CON_CHANNEL_AI;
		const char* classname = ScrString(self->classname, "");

		T4::engine::Com_Printf(channel, "^3  entity %d, classname '%s', targetname '%s', origin (%.0f %.0f %.0f), self.model '%s'\n",
			self->s.number, classname, ScrString((unsigned short)self->targetname, ""),
			self->r.currentOrigin[0], self->r.currentOrigin[1], self->r.currentOrigin[2],
			ScrString(self->model ? g_modelHashTbl[self->model] : 0, ""));

		if (_strnicmp(classname, "actor_", 6) != 0)
			return;

		ScriptScan scan;
		ScanScript(std::string("aitype/") + (classname + 6) + ".gsc", scan);

		for (const std::string& file : scan.read)
			T4::engine::Com_Printf(channel, "^3  read %s\n", file.c_str());
		for (const std::string& file : scan.missing)
			T4::engine::Com_Printf(channel, "^3  script not found: %s\n", file.c_str());
		for (const std::string& model : scan.models)
		{
			T4::engine::Com_Printf(channel, "^3  expected model '%s': %s, %s\n", model.c_str(),
				IsPrecached(model) ? "precached" : "NOT precached",
				IsXModelLoaded(model) ? "xmodel loaded" : "xmodel NOT loaded");
		}
		for (const std::string& expression : scan.expressions)
			T4::engine::Com_Printf(channel, "^3  setModel argument not resolved: %s\n", expression.c_str());
		if (!scan.read.empty() && scan.models.empty() && scan.expressions.empty())
			T4::engine::Com_Printf(channel, "^3  no setModel in main() of these scripts\n");
	}
}

void PatchT4MAM_ActorModelDiag()
{
	static auto no_model_hook = safetyhook::create_mid(T4M::GetAddress("Actor_Think_DeleteNoModel_site"), [](SafetyHookContext& ctx)
	{
		ReportAiWithoutModel(reinterpret_cast<const T4::engine::gentity_s*>(ctx.ebp));
	});
}
