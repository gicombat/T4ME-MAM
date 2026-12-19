// ==========================================================
// T4M project
//
// Component: clientdll
// Purpose: Large gamestates (> 31 fragments, maps with many models) over the SP loopback link: fixes the
//          endless "dropped gamestate, resending".
//
//   Fix A: Netchan_Process (sub_6786A0) tests each fragment bit with setnle, which reads bit 31 as "not set": a
//          gamestate of 32+ fragments never completes. setnle -> setnz @0x678B59.
//   Fix B: loopback queue 16 -> 128 slots (VirtualAlloc'd). The resend-drain of SV_SendClientGameState (loc_62F536)
//          bursts ~33 fragments at once and the queue drops the oldest. 128 = the fragmenter's own ceiling;
//          slot 0x4F8 / payload 0x4F0 unchanged.
//
//   loopbacks[] (0x3695368) is only referenced by NET_GetLoopPacket and NET_SendLoopPacket, both replaced.
//   Delivery timing stays vanilla: a flush hook would skip the loading cinematic.
// ==========================================================

#include "StdInc.h"
#include "T4.h"
#include "MemoryMgr.h"
#include <cstring>

namespace LoopbackEngine
{
    // --- queue geometry. Only N_SLOTS changes vs vanilla (16); slot stride / payload stay.
    static const int N_SLOTS     = 128;                  // MAX_LOOPBACK (vanilla 16) = fragmenter cap (0x24600/0x48C)
    static const int MASK        = N_SLOTS - 1;          // 0x7F  (vanilla 0x0F)
    static const int SLOT_SIZE   = 0x4F8;                // loopmsg_t stride (unchanged)
    static const int PAYLOAD     = 0x4F0;                // MAX_PACKETLEN (unchanged)
    static const int GET_OFF     = N_SLOTS * SLOT_SIZE;  // 0x27C00 (vanilla 0x4F80) -> loopback_t.get
    static const int SEND_OFF    = GET_OFF + 4;          // 0x27C04 (vanilla 0x4F84) -> loopback_t.send
    static const int LOOP_STRIDE = GET_OFF + 8;          // 0x27C08 (vanilla 0x4F88) -> per-direction stride

    // VirtualAlloc'd 2 * LOOP_STRIDE (loopbacks[0] = client->server, [1] = server->client). Zero-init.
    static char* g_loopbackBase = nullptr;

    // Huffman warm-up (timing) on first send — faithful to vanilla sub_678FF0 head.
    // Resolved at runtime in PatchT4MAM_Loopback() (variant-aware; avoids static-init before AddrMap).
    typedef void (__cdecl* HuffWarm_t)(void);
    static HuffWarm_t HuffWarmup   = nullptr;   // 0x677BC0 MSG_InitHuffman
    static int*       g_huffInited = nullptr;   // 0x368FCFC msg_huffmanInited
}

extern "C" int  __cdecl T4M_NET_GetLoopPacket_recon (int sock, char* msg, char* from);
extern "C" void __cdecl T4M_NET_SendLoopPacket_recon(int length, int netsrc, void* data, int adr10);

// sub_678F30 NET_GetLoopPacket — usercall(sock@edx, net_message@edi, from@stack) -> eax. Dequeues one packet.
extern "C" int __cdecl T4M_NET_GetLoopPacket_recon(int sock, char* msg, char* from)
{
    using namespace LoopbackEngine;

    char* loop  = g_loopbackBase + sock * LOOP_STRIDE;
    int*  pget  = (int*)(loop + GET_OFF);
    int*  psend = (int*)(loop + SEND_OFF);

    // drop-oldest: if more than the queue holds is pending, keep only the newest N_SLOTS
    if (*psend - *pget > N_SLOTS)
        *pget = *psend - N_SLOTS;
    if (*pget >= *psend)
        return 0;                                   // queue empty

    int   i        = *pget & MASK;
    (*pget)++;                                      // vanilla: lock xadd [get],1 (loopback is single-threaded)
    char* slot     = loop + i * SLOT_SIZE;
    int   datalen  = *(int*)  (slot + PAYLOAD);     // slot+0x4F0
    short typeword = *(short*)(slot + PAYLOAD + 4); // slot+0x4F4

    char* mdata = *(char**)(msg + 8);               // net_message->data
    memcpy(mdata, slot, datalen);

    // from = NA_LOOPBACK netadr (0x18): type(dword)=2 @+0, port word @+8, rest zero
    memset(from, 0, 0x18);
    *(int*)  (from + 0) = 2;
    *(short*)(from + 8) = typeword;

    // strip the leading sock/header byte the sender prepended, then cursize = datalen-1
    memmove(mdata, mdata + 1, datalen - 1);
    *(int*)(msg + 0x14) = datalen - 1;              // net_message->cursize
    return 1;
}

// sub_678FF0 NET_SendLoopPacket — usercall(length@eax, netsrc, data, netadr...) -> void. Enqueues one packet.
//   adr10 = netadr+8 (vanilla arg_10); its low word is the loopback sock.
extern "C" void __cdecl T4M_NET_SendLoopPacket_recon(int length, int netsrc, void* data, int adr10)
{
    using namespace LoopbackEngine;

    if (*g_huffInited == 0) { *g_huffInited = 1; HuffWarmup(); }

    unsigned char payload[PAYLOAD];                 // 0x4F0 scratch (vanilla var_4F0)
    int curlen = 0;

    // prepend the 1-byte sock/header (low byte of netsrc)
    if (curlen < PAYLOAD)
        payload[curlen++] = (unsigned char)netsrc;

    // append the data (vanilla skips if it would exceed MAX_PACKETLEN -> truncate)
    int total = curlen + length;
    if (total <= PAYLOAD)
    {
        memcpy(&payload[curlen], data, length);
        curlen = total;
    }

    // decode destination queue + stored type word (faithful to vanilla sock decode)
    int typeword = 0;
    int destSock;
    if (netsrc < 1)        { typeword = netsrc; destSock = 1; }
    else if (netsrc == 1)  { destSock = (unsigned short)adr10; }  // arg_10 = netadr+8 word
    else                   { destSock = netsrc; }

    char* loop  = g_loopbackBase + destSock * LOOP_STRIDE;
    int*  psend = (int*)(loop + SEND_OFF);
    int   i     = *psend & MASK;
    char* slot  = loop + i * SLOT_SIZE;

    memcpy(slot, payload, curlen);
    *(int*)  (slot + PAYLOAD)     = curlen;          // datalen
    *(short*)(slot + PAYLOAD + 4) = (short)typeword; // type word
    (*psend)++;                                      // vanilla: lock xadd [send],1
}

// --- __usercall shims (detour targets). Marshal register args -> cdecl recon. ---

// sub_678F30: sock@<edx>, net_message@<edi>, from(stack [esp+4]). Ends 'retn' (caller cleans 'from').
static __declspec(naked) void T4M_NET_GetLoopPacket_usercall()
{
    __asm
    {
        mov  eax, [esp+4]     // from (caller's stack arg)
        push eax              // arg3 = from
        push edi              // arg2 = net_message
        push edx              // arg1 = sock
        call T4M_NET_GetLoopPacket_recon
        add  esp, 12          // pop our 3 args (eax = return preserved)
        retn                  // caller cleans original 'from'
    }
}

// sub_678FF0: length@eax, stack [+4] netsrc, [+8] data, [+0x14] netadr+8. Args are pushed again: the pushed length would
// split the originals from the return address. Caller cleans.
static __declspec(naked) void T4M_NET_SendLoopPacket_usercall()
{
    __asm
    {
        push dword ptr [esp+14h]   // arg4 = adr10 (netadr+8)         [esp now -4]
        push dword ptr [esp+0Ch]   // arg3 = data   (orig [+8])       [esp now -8]
        push dword ptr [esp+0Ch]   // arg2 = netsrc (orig [+4])       [esp now -0xC]
        push eax                   // arg1 = length
        call T4M_NET_SendLoopPacket_recon
        add  esp, 16               // pop our 4 args
        retn                       // caller cleans original stack args
    }
}

// Install. No engine prints here (Sys_RunInit). If the allocation fails, the vanilla 16-slot queue stays.
void PatchT4MAM_Loopback()
{
    using namespace LoopbackEngine;

    // --- Fix A: setnle (0F 9F) -> setnz (0F 95) in loc_678B40. Byte-pattern guarded (abort if the exe differs).
    DWORD fragSite = T4M::GetAddress("Netchan_Process_fragComplete_site");  // 0x678B58 (guard) / +1 patched
    if (*(unsigned char*)fragSite       == 0x0F &&
        *(unsigned char*)(fragSite + 1) == 0x9F &&
        *(unsigned char*)(fragSite + 2) == 0xC2)
    {
        Memory::VP::Patch<uint8_t>(fragSite + 1, 0x95);   // setnle dl -> setnz dl
    }

    // Resolve loopback recon dependencies (variant-aware; used only at runtime by the recons).
    HuffWarmup   = (HuffWarm_t)T4M::GetAddress("MSG_InitHuffman");
    g_huffInited = (int*)      T4M::GetAddress("msg_huffmanInited");

    g_loopbackBase = (char*)VirtualAlloc(NULL, (SIZE_T)LOOP_STRIDE * 2,
                                         MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!g_loopbackBase)
        return;   // keep vanilla 16-slot queue, no detour, no flush hook

    Detours::X86::DetourFunction((uintptr_t)T4M::GetAddress("NET_GetLoopPacket"),
                                 (uintptr_t)&T4M_NET_GetLoopPacket_usercall,
                                 Detours::X86Option::USE_JUMP);
    Detours::X86::DetourFunction((uintptr_t)T4M::GetAddress("NET_SendLoopPacket"),
                                 (uintptr_t)&T4M_NET_SendLoopPacket_usercall,
                                 Detours::X86Option::USE_JUMP);
}
