/*----------------------------------------------------------
OpenKey - The Cross platform Open source Vietnamese Keyboard application.

This file is belong to the OpenKey project, Win32 version
which is released under GPL license.

Game mode ("Chế độ game").
-----------------------------------------------------------*/
#include "GameMode.h"
#include "AppRules.h"
#include <shellapi.h>

int vGameMode = 1;

//full screen apps that are not games
static const wchar_t* NOT_GAMES[] = {
	//browsers (full screen video, F11)
	L"chrome.exe", L"msedge.exe", L"firefox.exe", L"opera.exe", L"opera_gx.exe", L"brave.exe", L"vivaldi.exe",
	L"browser.exe", L"coccoc.exe", L"iexplore.exe", L"arc.exe", L"zen.exe", L"floorp.exe", L"waterfox.exe",
	//video players, slides, documents
	L"vlc.exe", L"potplayer.exe", L"potplayer64.exe", L"potplayermini.exe", L"potplayermini64.exe",
	L"mpc-hc.exe", L"mpc-hc64.exe", L"mpc-be.exe", L"mpc-be64.exe", L"mpv.exe", L"wmplayer.exe", L"kmplayer.exe",
	L"powerpnt.exe", L"acrord32.exe", L"acrobat.exe", L"sumatrapdf.exe", L"foxitpdfreader.exe",
	//remote desktop, virtual machines: user types normally there
	L"mstsc.exe", L"msrdc.exe", L"vmware.exe", L"vmware-vmx.exe", L"virtualboxvm.exe", L"vmconnect.exe",
	L"anydesk.exe", L"teamviewer.exe", L"ultraviewer_desktop.exe", L"parsecd.exe",
	//meetings, editors, system
	L"zoom.exe", L"teams.exe", L"ms-teams.exe", L"code.exe", L"devenv.exe", L"windowsterminal.exe",
	L"explorer.exe", L"applicationframehost.exe", L"searchhost.exe", L"startmenuexperiencehost.exe",
	L"shellexperiencehost.exe", L"lockapp.exe", L"textinputhost.exe",
};

static bool isNotGame(const wstring& exe) {
	for (const wchar_t* name : NOT_GAMES)
		if (exe == name) return true;
	return false;
}

bool gameModeIsGameWindow(HWND hWnd) {
	if (hWnd == NULL || !IsWindowVisible(hWnd) || IsIconic(hWnd))
		return false;
	DWORD pid = 0;
	GetWindowThreadProcessId(hWnd, &pid);
	if (pid == GetCurrentProcessId())
		return false;

	wchar_t cls[64] = { 0 };
	GetClassNameW(hWnd, cls, 64);
	if (wcscmp(cls, L"Progman") == 0 || wcscmp(cls, L"WorkerW") == 0 || wcscmp(cls, L"Shell_TrayWnd") == 0 ||
		wcscmp(cls, L"Windows.UI.Core.CoreWindow") == 0)
		return false;

	//exclusive full screen Direct3D app: always a game (or a game like app)
	QUERY_USER_NOTIFICATION_STATE state;
	bool d3dFullScreen = SUCCEEDED(SHQueryUserNotificationState(&state)) && state == QUNS_RUNNING_D3D_FULL_SCREEN;

	if (!d3dFullScreen) {
		//borderless window covering the whole monitor (taskbar included)
		RECT wr;
		if (!GetWindowRect(hWnd, &wr))
			return false;
		MONITORINFO mi = { sizeof(mi) };
		if (!GetMonitorInfo(MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST), &mi))
			return false;
		if (wr.left > mi.rcMonitor.left || wr.top > mi.rcMonitor.top ||
			wr.right < mi.rcMonitor.right || wr.bottom < mi.rcMonitor.bottom)
			return false;
		if ((GetWindowLongW(hWnd, GWL_STYLE) & WS_CAPTION) == WS_CAPTION)
			return false; //maximized normal window (auto hide taskbar)
	}

	wstring exe = appRuleExeOfWindow(hWnd);
	if (exe.empty() || isNotGame(exe))
		return false;
	return true;
}
