#pragma once

namespace T4
{
	namespace engine
	{
		// Function
		WEAK symbol<void(const char* text, vec4_t* color)>ConDrawInput_Text{ "ConDrawInput_Text" };
		WEAK symbol<void(const char* text, int numChars, vec4_t* color)> ConDrawInput_TextLimitChars{"ConDrawInput_TextLimitChars"};


		// WaW sub_474620 — usercall(localClientNum@esi). CSV key "ResetClientSnapshotSlot" is this function.
		inline void Con_Close(int localClientNum)
		{
			static void* fn = reinterpret_cast<void*>(T4M::GetAddress("ResetClientSnapshotSlot"));
			__asm
			{
				mov  esi, localClientNum
				call fn
			}
		}

		// Variable
		WEAK symbol<ConDrawInputGlob> conDraw{ "conDraw" };
	}
} // namespace T4::engine
