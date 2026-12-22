/*----------------------------------------------------------
OpenKey - The Cross platform Open source Vietnamese Keyboard application.

Copyright (C) 2019 Mai Vu Tuyen
Contact: maivutuyen.91@gmail.com
Github: https://github.com/tuyenvm/OpenKey
Fanpage: https://www.facebook.com/OpenKeyVN

This file is belong to the OpenKey project, Win32 version
which is released under GPL license.
You can fork, modify, improve this program. If you
redistribute your new version, it MUST be open source.
-----------------------------------------------------------*/
#include "SystemTrayHelper.h"
#include "AppDelegate.h"
#include "UITheme.h"
#include "TrayFlyout.h"

#define WM_TRAYMESSAGE (WM_USER + 1)
#define TRAY_ICONUID 100

static NOTIFYICONDATA nid;
static HWND _trayWindow = NULL;
#define OTHER_IME_TIMER 2021

HWND SystemTrayHelper::getWindow() {
	return _trayWindow;
}
static TrayFlyout* flyout = NULL;

static void showFlyout() {
	if (flyout == NULL)
		flyout = new TrayFlyout(GetModuleHandle(NULL));
	flyout->showAtCursor();
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam) {
	static UINT taskbarCreated;

	switch (message) {
	case WM_CREATE:
		taskbarCreated = RegisterWindowMessage(_T("TaskbarCreated"));
		break;
	case WM_USER+2019:
		AppDelegate::getInstance()->onControlPanel();
		break;
	case WM_OPENKEY_ACTION:
		AppDelegate::getInstance()->onAction((int)wParam);
		break;
	case WM_TIMER:
		if (wParam == OTHER_IME_TIMER)
			AppDelegate::getInstance()->onAction(OPENKEY_ACTION_CHECK_OTHER_IME);
		break;
	case WM_SETTINGCHANGE:
		//Windows light/dark theme changed
		if (lParam && lstrcmpW((LPCWSTR)lParam, L"ImmersiveColorSet") == 0) {
			if (vThemeMode == THEME_SYSTEM)
				ui::onThemeSettingChanged();
			SystemTrayHelper::updateData(); //taskbar may have changed between light and dark
		}
		return DefWindowProc(hWnd, message, wParam, lParam);
	case WM_DISPLAYCHANGE:
	case WM_DPICHANGED:
		SystemTrayHelper::updateData(); //redraw the tray icon for the new scale
		return DefWindowProc(hWnd, message, wParam, lParam);
	case WM_TRAYMESSAGE: {
		if (lParam == WM_LBUTTONDBLCLK) {
			AppDelegate::getInstance()->onControlPanel();
		}
		if (lParam == WM_LBUTTONUP) {
			AppDelegate::getInstance()->onToggleVietnamese();
			SystemTrayHelper::updateData();
		} else if (lParam == WM_RBUTTONUP) {
			//modern tray menu
			SetForegroundWindow(hWnd);
			showFlyout();
		}
	}
	break;
	default:
		// if the taskbar is restarted, add the system tray icon again
		if (message == taskbarCreated) {
			Shell_NotifyIcon(NIM_ADD, &nid);
		}
		return DefWindowProc(hWnd, message, wParam, lParam);
	}
	return 0;
}

HWND SystemTrayHelper::createFakeWindow(const HINSTANCE & hIns) {
	//create fake window
	WNDCLASSEXW wcex;
	wcex.cbSize = sizeof(WNDCLASSEX);
	wcex.style = 0;
	wcex.lpfnWndProc = WndProc;
	wcex.cbClsExtra = 0;
	wcex.cbWndExtra = 0;
	wcex.hInstance = hIns;
	wcex.hIcon = LoadIcon(hIns, MAKEINTRESOURCE(IDI_APP_ICON));
	wcex.hCursor = NULL;
	wcex.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
	wcex.lpszMenuName = NULL;
	wcex.lpszClassName = APP_CLASS;
	wcex.hIconSm = NULL;
	ATOM atom = RegisterClassExW(&wcex);
	HWND hWnd = CreateWindowW(APP_CLASS, _T(""), WS_OVERLAPPEDWINDOW,
		CW_USEDEFAULT, 0, CW_USEDEFAULT, 0, nullptr, nullptr, hIns, nullptr);
	if (!hWnd) {
		return NULL;
	}
	ShowWindow(hWnd, 0);
	UpdateWindow(hWnd);
	_trayWindow = hWnd;
	SetTimer(hWnd, OTHER_IME_TIMER, 30000, NULL); //other Vietnamese input methods running
	PostMessage(hWnd, WM_OPENKEY_ACTION, OPENKEY_ACTION_CHECK_OTHER_IME, 0);
	ui::allowDarkMenus(hWnd);
	return hWnd;
}

static HICON currentTrayIcon = NULL;

//taskbar uses its own light/dark setting ("Choose your default Windows mode")
static bool taskbarIsLight() {
	DWORD value = 0, size = sizeof(value);
	if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
		L"SystemUsesLightTheme", RRF_RT_REG_DWORD, NULL, &value, &size) == ERROR_SUCCESS) {
		return value != 0;
	}
	return false;
}

//small icon size for the DPI of the monitor that has the taskbar
static int trayIconSize() {
	HWND taskbar = FindWindowW(L"Shell_TrayWnd", NULL);
	int dpi = ui::dpiForMonitor(MonitorFromWindow(taskbar, MONITOR_DEFAULTTOPRIMARY));
	typedef int (WINAPI *fnGetSystemMetricsForDpi)(int, UINT);
	static fnGetSystemMetricsForDpi f = (fnGetSystemMetricsForDpi)GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetSystemMetricsForDpi");
	int size = f ? f(SM_CXSMICON, (UINT)dpi) : MulDiv(GetSystemMetrics(SM_CXSMICON), dpi, 96);
	return size < 16 ? 16 : size;
}

/**
 * Draw the tray icon at runtime (sharp at any scale):
 * - color: rounded square like the app logo (blue for V, gray for E) with a white letter
 * - monochrome: letter only, white on a dark taskbar, near-black on a light taskbar
 */
static HICON createTrayIcon(const bool& viet, const bool& mono) {
	using namespace Gdiplus;
	int size = trayIconSize();
	Bitmap bmp(size, size, PixelFormat32bppARGB);
	Graphics g(&bmp);
	g.SetSmoothingMode(SmoothingModeAntiAlias);
	g.SetPixelOffsetMode(PixelOffsetModeHalf);
	g.Clear(Color(0, 0, 0, 0));

	REAL s = (REAL)size;
	if (!mono) {
		GraphicsPath bg;
		REAL r = s * 0.46f; //corner diameter
		bg.AddArc(0.0f, 0.0f, r, r, 180, 90);
		bg.AddArc(s - r, 0.0f, r, r, 270, 90);
		bg.AddArc(s - r, s - r, r, r, 0, 90);
		bg.AddArc(0.0f, s - r, r, r, 90, 90);
		bg.CloseFigure();
		LinearGradientBrush brush(PointF(0, 0), PointF(s, s),
			viet ? Color(255, 37, 99, 235) : Color(255, 100, 108, 122),
			viet ? Color(255, 6, 182, 212) : Color(255, 148, 156, 168));
		g.FillPath(&brush, &bg);
	}

	//letter, centered by its real outline
	FontFamily family(L"Segoe UI");
	GraphicsPath letter;
	StringFormat format(StringFormat::GenericTypographic());
	letter.AddString(viet ? L"V" : L"E", -1, &family, FontStyleBold, s, PointF(0, 0), &format);
	RectF bounds;
	letter.GetBounds(&bounds);
	REAL target = mono ? s * 0.92f : s * 0.66f;	//letter height
	REAL scale = target / (bounds.Height > 0 ? bounds.Height : 1);
	Matrix m;
	m.Translate(s / 2, s / 2);
	m.Scale(scale, scale);
	m.Translate(-(bounds.X + bounds.Width / 2), -(bounds.Y + bounds.Height / 2));
	letter.Transform(&m);

	Color textColor = !mono ? Color(255, 255, 255, 255)
		: (taskbarIsLight() ? Color(255, 28, 28, 28) : Color(255, 255, 255, 255));
	SolidBrush textBrush(textColor);
	g.FillPath(&textBrush, &letter);

	HICON icon = NULL;
	bmp.GetHICON(&icon);
	return icon;
}

static void loadTrayIcon() {
	LoadString(GetModuleHandle(0), vLanguage ? IDS_TRAY_TITLE_2 : IDS_TRAY_TITLE, nid.szTip, 128);
	HICON icon = createTrayIcon(vLanguage != 0, vUseGrayIcon != 0);
	if (icon == NULL) {
		//fallback: icons in resources
		int res = vLanguage ? (vUseGrayIcon ? IDI_ICON_STATUS_VIET_10 : IDI_ICON_STATUS_VIET)
			: (vUseGrayIcon ? IDI_ICON_STATUS_ENG_10 : IDI_ICON_STATUS_ENG);
		nid.hIcon = LoadIcon(GetModuleHandle(0), MAKEINTRESOURCE(res));
		return;
	}
	nid.hIcon = icon;
}

void SystemTrayHelper::updateData() {
	HICON old = currentTrayIcon;
	loadTrayIcon();
	Shell_NotifyIcon(NIM_MODIFY, &nid);
	//icons created at runtime must be destroyed after the tray has the new one
	currentTrayIcon = nid.hIcon;
	if (old && old != currentTrayIcon) DestroyIcon(old);
	if (flyout && flyout->isVisible())
		flyout->fillData();
}

static HINSTANCE ins;
static int recreateCount = 0;

void SystemTrayHelper::_createSystemTrayIcon(const HINSTANCE& hIns) {
	HWND hWnd = createFakeWindow(ins);

	if (hWnd == NULL) { //Use timer to create
		if (recreateCount >= 5) {
			PostQuitMessage(0);
			return;
		}
		ins = hIns;
		SetTimer(NULL, 0, 1000 * 3, (TIMERPROC)&WaitToCreateFakeWindow);
		++recreateCount;
		return;
	}

	//create system tray
	nid.cbSize = sizeof(NOTIFYICONDATA);
	nid.hWnd = hWnd;
	nid.uID = TRAY_ICONUID;
	nid.uVersion = NOTIFYICON_VERSION;
	nid.uCallbackMessage = WM_TRAYMESSAGE;
	loadTrayIcon();
	LoadString(ins, IDS_APP_TITLE, nid.szTip, 128);
	nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;

	// Shell_NotifyIcon may fail if the system tray icon is not fully initialized
	const int maxRetries = 5;
	for (int attempt = 0; attempt < maxRetries; ++attempt) {
		if (Shell_NotifyIcon(NIM_ADD, &nid)) {
			break;
		}
		Sleep(1000);
	}
}


void CALLBACK SystemTrayHelper::WaitToCreateFakeWindow(HWND hwnd, UINT uMsg, UINT timerId, DWORD dwTime) {
	_createSystemTrayIcon(ins);
	KillTimer(0, timerId);
}

void SystemTrayHelper::createSystemTrayIcon(const HINSTANCE& hIns) {
	_createSystemTrayIcon(hIns);
}

void SystemTrayHelper::removeSystemTray() {
	Shell_NotifyIcon(NIM_DELETE, &nid);
}
