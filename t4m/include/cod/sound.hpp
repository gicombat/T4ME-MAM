#pragma once

namespace T4
{
	namespace engine
	{
		// sub_6B1440 — archives every channel's alias0/alias1 as (alias list, saveIndex) before a zone unload.
		WEAK symbol<void()> DB_SaveSounds{ "DB_SaveSounds" };

		// sub_5E5620 — clears the 256-entry name-hash cache in front of Com_FindSoundAlias.
		WEAK symbol<void()> Com_ResetSoundAliasCache{ "Com_ResetSoundAliasCache" };

		// sub_5E5670 — cached lookup; NULL when no loaded zone holds the alias.
		WEAK symbol<snd_alias_list_t*(const char*)> Com_FindSoundAlias{ "Com_FindSoundAlias" };

		// sub_6BBA10 — SND_Stop2DChannel was folded into it (identical body): sub_6B12C0 passes it for both.
		WEAK symbol<void(int)> SND_Stop3DChannel{ "SND_Stop3DChannel" };
		WEAK symbol<void(int)> SND_Stop2DChannel{ "SND_Stop3DChannel" };

		// sub_6BB920
		WEAK symbol<void(int)> SND_StopStreamChannel{ "SND_StopStreamChannel" };

		// sub_605C00 — WaW-only: CoD4 DSound_StopSample on the 4 voice playback samples.
		WEAK symbol<void()> Voice_StopAllPlayback{ "Voice_StopAllPlayback" };

		// WaW sub_6BBAE0 — usercall(index@eax) -> al ; driver half of the stream free test (callers also check channelAliasHash).
		inline bool SND_IsStreamChannelFree(int index)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("SND_IsStreamChannelFree"));
			bool isFree;
			__asm
			{
				mov  eax, index
				call fn
				mov  isFree, al
			}
			return isFree;
		}
	}
}
