// ==========================================================
// T4M project
//
// Component: clientdll
// Purpose: R_CreateWindow reconstruction: r_noborder window style, and a
//          windowed position saved on a monitor that is gone (laptop
//          unplugged from its external screen) pulled back on screen
//
// Initial author: NTAuthority
// Adapated: 2015-07-10
// Started: 2011-05-21
// ==========================================================

#include "StdInc.h"

using namespace T4::engine;

dvar_t* r_noborder;

namespace
{
	constexpr int kMinVisibleEdge = 64;

	// The caption sits right above the client's top edge: with that edge on a monitor the window
	// can be dragged, or its frame was pushed off-screen on purpose (border-hiding vid_xpos/vid_ypos).
	bool R_IsClientTopEdgeVisible(const RECT& client)
	{
		const RECT edge = { client.left, client.top, client.right, client.top + 1 };
		const HMONITOR monitor = MonitorFromRect(&edge, MONITOR_DEFAULTTONULL);
		if (!monitor)
			return false;

		MONITORINFO mi = { sizeof(mi) };
		if (!GetMonitorInfoA(monitor, &mi))
			return true;

		RECT visible;
		IntersectRect(&visible, &edge, &mi.rcMonitor);
		const int width = client.right - client.left;
		return visible.right - visible.left >= (width < kMinVisibleEdge ? width : kMinVisibleEdge);
	}

	int R_ClampWindowAxis(int pos, int size, int workMin, int workMax)
	{
		if (pos + size > workMax)
			pos = workMax - size;
		if (pos < workMin)
			pos = workMin;
		return pos;
	}

	// frame = AdjustWindowRectEx of the client rect, as CreateWindowExA sizes the window.
	void R_KeepWindowReachable(GfxWindowParms* wndParms, const RECT& frame)
	{
		const RECT client = {
			wndParms->x - frame.left,
			wndParms->y - frame.top,
			wndParms->x - frame.left + wndParms->displayWidth,
			wndParms->y - frame.top + wndParms->displayHeight };
		if (R_IsClientTopEdgeVisible(client))
			return;

		// Same monitor R_ChooseMonitor (sub_6D6180) took the D3D adapter from.
		const POINT corner = { wndParms->x, wndParms->y };
		MONITORINFO mi = { sizeof(mi) };
		if (!GetMonitorInfoA(MonitorFromPoint(corner, MONITOR_DEFAULTTOPRIMARY), &mi))
			return;

		const int x = R_ClampWindowAxis(wndParms->x, frame.right - frame.left, mi.rcWork.left, mi.rcWork.right);
		const int y = R_ClampWindowAxis(wndParms->y, frame.bottom - frame.top, mi.rcWork.top, mi.rcWork.bottom);
		Com_Printf(8, "Window at (%i, %i) is off-screen, moved to (%i, %i)\n", wndParms->x, wndParms->y, x, y);
		wndParms->x = x;
		wndParms->y = y;
	}
}

// @modified - sub_6D64F0 (R_CreateWindow). Windowed: r_noborder style, WS_VISIBLE in both
// styles; the position is pulled back onto a monitor when the client's top edge is off-screen.
// WM_MOVE (sub_606BE0) then writes the new position back to vid_xpos / vid_ypos.
bool __cdecl T4M::R_CreateWindow(GfxWindowParms* wndParms)
{
	DWORD exStyle;
	DWORD style;

	if (wndParms->fullscreen)
	{
		Com_Printf(8, "Attempting %i x %i fullscreen with 32 bpp at %i hz\n", wndParms->displayWidth, wndParms->displayHeight, wndParms->hz);
		exStyle = WS_EX_TOPMOST;
		style = WS_POPUP;
	}
	else
	{
		Com_Printf(8, "Attempting %i x %i window at (%i, %i)\n", wndParms->displayWidth, wndParms->displayHeight, wndParms->x, wndParms->y);
		exStyle = 0;
		style = r_noborder->current.enabled ? (WS_VISIBLE | WS_POPUP) : (WS_VISIBLE | WS_SYSMENU | WS_CAPTION);
	}

	RECT rect;
	rect.left = 0;
	rect.right = wndParms->displayWidth;
	rect.top = 0;
	rect.bottom = wndParms->displayHeight;
	AdjustWindowRectEx(&rect, style, FALSE, exStyle);

	if (!wndParms->fullscreen)
		R_KeepWindowReachable(wndParms, rect);

	const HINSTANCE hInstance = GetModuleHandleA(nullptr);
	wndParms->hwnd = CreateWindowExA(exStyle, "CoD-WaW", "Call of Duty", style, wndParms->x, wndParms->y,
		rect.right - rect.left, rect.bottom - rect.top, nullptr, nullptr, hInstance, nullptr);
	if (!wndParms->hwnd)
	{
		Com_Printf(8, "Couldn't create a window.\n");
		return false;
	}

	Com_Printf(8, "Game window successfully created.\n");
	return true;
}

// @wrapper - usercall(wndParms@esi) -> al. The caller (sub_6D6880) reuses esi afterwards.
__declspec(naked) void T4M::R_CreateWindow_Wrapper()
{
	__asm
	{
		push    esi
		call    T4M::R_CreateWindow
		add     esp, 4
		retn
	}
}

void PatchT4_NoBorder()
{
	r_noborder = T4::dvar::Dvar_RegisterBool(0, "r_noborder", DVAR_FLAG_ARCHIVE, "Remove the border when running in windowed mode (set vid_xpos and vid_ypos to 0).");

	Detours::X86::DetourFunction((uintptr_t)T4M::GetAddress("R_CreateWindow"), (uintptr_t)&T4M::R_CreateWindow_Wrapper, Detours::X86Option::USE_JUMP);
}
