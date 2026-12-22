/*----------------------------------------------------------
OpenKey - The Cross platform Open source Vietnamese Keyboard application.

This file is belong to the OpenKey project, Win32 version
which is released under GPL license.

Modern tray menu: a Windows 11 style flyout shown when user right-clicks the tray icon.
-----------------------------------------------------------*/
#include "TrayFlyout.h"
#include "AppDelegate.h"
#include "TsfBridge.h"
#include <dwmapi.h>

using namespace ui;
using namespace Gdiplus;

#define FLYOUT_W	400
#define HEADER_H	72
#define TILE_H		64
#define TILE_GAP	8
#define PAD			12

TrayFlyout::TrayFlyout(const HINSTANCE& hInstance)
	: ModernWindow(hInstance, L"OpenKey", FLYOUT_W, 600, false) {
	popup = true;
	style = WS_POPUP | WS_CLIPCHILDREN;
	exStyle = WS_EX_TOOLWINDOW | WS_EX_TOPMOST;
}

void TrayFlyout::onCreate() {
	vector<wstring> inputTypes, tableCodes;
	for (LPCTSTR s : OpenKeyManager::getInputType()) inputTypes.push_back(s);
	for (LPCTSTR s : OpenKeyManager::getTableCode()) tableCodes.push_back(s);

	vector<ItemPtr> list;
	list.push_back(segment(ICON_LANGUAGES, L"Chế độ gõ", L"", { L"Tiếng Việt", L"Tiếng Anh" },
		[]() { return vLanguage ? 0 : 1; },
		[](int i) {
			if ((i == 0) != (vLanguage != 0)) AppDelegate::getInstance()->onToggleVietnamese();
			SystemTrayHelper::updateData();
		}));
	list.push_back(segment(ICON_MECHANISM, L"Cơ chế gõ", L"", { L"Hook", L"TSF" },
		[]() { return vTypingMechanism == 1 && tsfIsInstalled() ? 1 : 0; },
		[](int i) { PostMessage(SystemTrayHelper::getWindow(), WM_OPENKEY_ACTION, i == 1 ? OPENKEY_ACTION_MECHANISM_TSF : OPENKEY_ACTION_MECHANISM_HOOK, 0); }));
	ItemPtr d = dropdown(ICON_KEYBOARD, L"Kiểu gõ", L"", inputTypes,
		[]() { return vInputType; },
		[](int i) { AppDelegate::getInstance()->onInputType(i); SystemTrayHelper::updateData(); });
	d->controlWidth = 170; list.push_back(d);
	d = dropdown(ICON_FONT, L"Bảng mã", L"", tableCodes,
		[]() { return vCodeTable; },
		[](int i) { AppDelegate::getInstance()->onTableCode(i); SystemTrayHelper::updateData(); });
	d->controlWidth = 170; list.push_back(d);

	ItemPtr t;
	t = toggle(ICON_SPELL, L"Kiểm tra chính tả", L"", []() { return vCheckSpelling ? 1 : 0; },
		[](int) { AppDelegate::getInstance()->onToggleCheckSpelling(); SystemTrayHelper::updateData(); });
	t->showState = false; list.push_back(t);
	t = toggle(ICON_LIGHTNING, L"Gõ tắt", L"", []() { return vUseMacro ? 1 : 0; },
		[](int) { AppDelegate::getInstance()->onToggleUseMacro(); SystemTrayHelper::updateData(); });
	t->showState = false; list.push_back(t);
	t = toggle(ICON_SPARKLES, L"Loại trừ ứng dụng thông minh", L"", []() { return vUseSmartSwitchKey ? 1 : 0; },
		[](int) { AppDelegate::getInstance()->onToggleUseSmartSwitchKey(); SystemTrayHelper::updateData(); });
	t->showState = false; list.push_back(t);
	t = toggle(ICON_LANGUAGES, L"Tự tắt khi gõ tiếng Nhật", L"", []() { return vAutoSwitchByIME ? 1 : 0; },
		[](int) { AppDelegate::getInstance()->onToggleAutoSwitchByIME(); SystemTrayHelper::updateData(); });
	t->showState = false; list.push_back(t);
	setItems(list);

	//quick action tiles
	struct Action { LPCWSTR icon; LPCWSTR label; std::function<void()> fn; };
	vector<Action> actions = {
		{ ICON_BOOK, L"Bảng gõ tắt", []() { AppDelegate::getInstance()->onMacroTable(); } },
		{ ICON_REPLACE, L"Chuyển mã", []() { AppDelegate::getInstance()->onConvertTool(); } },
		{ ICON_CLIPBOARD, L"Chuyển nhanh", []() { AppDelegate::getInstance()->onQuickConvert(); } },
		{ ICON_SETTINGS, L"Cài đặt", []() { AppDelegate::getInstance()->onControlPanel(); } },
		{ ICON_INFO, L"Giới thiệu", []() { AppDelegate::getInstance()->onOpenKeyAbout(); } },
		{ ICON_POWER, L"Thoát", []() { AppDelegate::getInstance()->onOpenKeyExit(); } },
	};
	actionButtons.clear();
	for (Action& a : actions) {
		std::function<void()> fn = a.fn;
		actionButtons.push_back(freeTile(a.icon, a.label, [this, fn]() { runAction(fn); }, a.icon == wstring(ICON_POWER)));
	}
	freeItems = actionButtons;

	//rounded corners on Windows 11
	DWORD corner = 2; //DWMWCP_ROUND
	DwmSetWindowAttribute(hDlg, 33 /*DWMWA_WINDOW_CORNER_PREFERENCE*/, &corner, sizeof(corner));
}

void TrayFlyout::layout() {
	int rows = ((int)actionButtons.size() + 2) / 3;
	footerH = S(PAD) * 2 + rows * S(TILE_H) + (rows - 1) * S(TILE_GAP);
	listRect = { 0, S(HEADER_H), clientW, clientH - footerH };
	listPadding = S(PAD);
	int tileW = (clientW - S(PAD) * 2 - S(TILE_GAP) * 2) / 3;
	int y0 = clientH - footerH + S(PAD);
	for (size_t i = 0; i < actionButtons.size(); i++) {
		int col = (int)i % 3, row = (int)i / 3;
		int x = S(PAD) + col * (tileW + S(TILE_GAP));
		int y = y0 + row * (S(TILE_H) + S(TILE_GAP));
		actionButtons[i]->rc = { x, y, x + tileW, y + S(TILE_H) };
	}
}

void TrayFlyout::paintBackground(HDC hdc, Graphics& g) {
	const Palette& p = pal();
	//header: icon, name, author, current mode badge
	int iconSize = S(32);
	HICON hIcon = (HICON)LoadImage(hInstance, MAKEINTRESOURCE(IDI_APP_ICON), IMAGE_ICON, iconSize, iconSize, LR_DEFAULTCOLOR);
	int iy = (S(HEADER_H) - iconSize) / 2;
	if (hIcon) {
		DrawIconEx(hdc, S(PAD) + S(4), iy, hIcon, iconSize, iconSize, 0, NULL, DI_NORMAL);
		DestroyIcon(hIcon);
	}
	int tx = S(PAD) + S(4) + iconSize + S(12);
	RECT r1 = { tx, iy - S(2), clientW - S(100), iy + S(18) };
	text(hdc, L"OpenKey", r1, FONT_SUBTITLE, p.text, DT_SINGLELINE | DT_LEFT | DT_VCENTER);
	SIZE nameSize = measure(hdc, L"OpenKey", FONT_SUBTITLE);
	drawAdminBadge(g, hdc, tx + nameSize.cx + S(8), (r1.top + r1.bottom) / 2, S(18));
	RECT r2 = { tx, iy + S(18), clientW - S(100), iy + S(36) };
	text(hdc, L"Bản của Nguyễn Hùng Phong", r2, FONT_CAPTION, p.text2, DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_END_ELLIPSIS);

	bool viet = vLanguage != 0;
	LPCWSTR mode = viet ? L"V  Tiếng Việt" : L"E  Tiếng Anh";
	SIZE ms = measure(hdc, mode, FONT_CAPTION);
	RECT badge = { clientW - S(PAD) - S(4) - ms.cx - S(20), S(HEADER_H) / 2 - S(12), clientW - S(PAD) - S(4), S(HEADER_H) / 2 + S(12) };
	fillRound(g, badge, (float)(badge.bottom - badge.top) / 2.0f, viet ? p.accent : p.toggleOff);
	text(hdc, mode, badge, FONT_CAPTION, viet ? p.accentText : p.bg, DT_SINGLELINE | DT_VCENTER | DT_CENTER);

	//footer background
	RECT fr = { 0, clientH - footerH, clientW, clientH };
	fillRect(hdc, fr, isDark() ? RGB(28, 28, 28) : RGB(238, 238, 238));
	RECT line = { 0, fr.top, clientW, fr.top + 1 };
	fillRect(hdc, line, p.divider);
}

void TrayFlyout::paintOverlay(HDC hdc, Graphics& g) {
	//thin border (Windows 10 has no DWM border for popups)
	RECT all = { 0, 0, clientW, clientH };
	SetDCBrushColor(hdc, isDark() ? RGB(70, 70, 70) : RGB(200, 200, 200));
	FrameRect(hdc, &all, (HBRUSH)GetStockObject(DC_BRUSH));
}

void TrayFlyout::runAction(std::function<void()> action) {
	hideFlyout();
	action();
}

void TrayFlyout::hideFlyout() {
	if (hDlg && IsWindowVisible(hDlg)) ShowWindow(hDlg, SW_HIDE);
}

void TrayFlyout::onClose() {
	hideFlyout();
}

bool TrayFlyout::isVisible() {
	return hDlg && IsWindowVisible(hDlg);
}

LRESULT TrayFlyout::handleMessage(UINT msg, WPARAM wParam, LPARAM lParam, bool& handled) {
	if (msg == WM_ACTIVATE && LOWORD(wParam) == WA_INACTIVE) {
		//click outside: close like a menu
		hideFlyout();
	}
	return 0;
}

void TrayFlyout::showAtCursor() {
	//use the scale of the monitor where the tray icon was clicked
	POINT pt;
	GetCursorPos(&pt);
	int monitorDpi = dpiForPoint(pt);
	setDpi(monitorDpi);
	if (!hDlg) {
		if (!createWindow(pt.x, pt.y, S(FLYOUT_W), S(600))) return;
	}
	windowDpi = monitorDpi;
	//fit height to content
	relayout();
	int clientHeight = S(HEADER_H) + contentHeight + footerH;
	RECT rc = { 0, 0, S(FLYOUT_W), clientHeight };
	adjustWindowRect(rc, style, exStyle, windowDpi);
	int w = rc.right - rc.left, h = rc.bottom - rc.top;

	//place near the cursor (tray area), inside the work area
	MONITORINFO mi = { sizeof(mi) };
	GetMonitorInfo(MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST), &mi);
	RECT wa = mi.rcWork;
	int margin = S(12);
	int x = pt.x - w / 2;
	int y = pt.y - h - margin;
	if (x + w > wa.right - margin) x = wa.right - margin - w;
	if (x < wa.left + margin) x = wa.left + margin;
	if (y < wa.top + margin) y = pt.y + margin;	//taskbar on top
	if (y + h > wa.bottom - margin) y = wa.bottom - margin - h;
	if (pt.x < wa.left) x = wa.left + margin;		//taskbar on left
	if (pt.x > wa.right) x = wa.right - margin - w;	//taskbar on right

	SetWindowPos(hDlg, HWND_TOPMOST, x, y, w, h, SWP_SHOWWINDOW);
	applyWindowTheme(hDlg);
	SetForegroundWindow(hDlg);
	SetFocus(hDlg);
	InvalidateRect(hDlg, NULL, FALSE);
}
