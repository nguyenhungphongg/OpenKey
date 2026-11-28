/*----------------------------------------------------------
OpenKey - The Cross platform Open source Vietnamese Keyboard application.

This file is belong to the OpenKey project, Win32 version
which is released under GPL license.

Modern UI: theme (light/dark), DPI, fonts and drawing helpers.
-----------------------------------------------------------*/
#include "UITheme.h"
#include <dwmapi.h>
#include <Uxtheme.h>
#include <set>

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "UxTheme.lib")

extern int vThemeMode;

using namespace Gdiplus;

namespace ui {

	static ULONG_PTR _gdiplusToken = 0;
	static int _dpi = 96;
	static bool _dark = false;
	static HFONT _fonts[FONT_COUNT] = { 0 };
	static HBRUSH _inputBrush = NULL, _bgBrush = NULL;
	static std::set<HWND> _windows;
	static DWORD _buildNumber = 0;

	//undocumented uxtheme functions for dark menus (Windows 10 1903+)
	typedef int (WINAPI *fnSetPreferredAppMode)(int mode);
	typedef void (WINAPI *fnFlushMenuThemes)();
	typedef bool (WINAPI *fnAllowDarkModeForWindow)(HWND hWnd, bool allow);
	static fnSetPreferredAppMode _setPreferredAppMode = NULL;
	static fnFlushMenuThemes _flushMenuThemes = NULL;
	static fnAllowDarkModeForWindow _allowDarkModeForWindow = NULL;

	static const Palette LIGHT = {
		RGB(243, 243, 243),									//bg
		RGB(251, 251, 251), RGB(246, 246, 246), RGB(240, 240, 240), RGB(229, 229, 229), //card
		RGB(26, 26, 26), RGB(96, 96, 96), RGB(160, 160, 160),	//text
		RGB(0, 95, 184), RGB(25, 110, 191), RGB(255, 255, 255),	//accent
		RGB(253, 253, 253), RGB(245, 245, 245), RGB(214, 214, 214), //control
		RGB(255, 255, 255), RGB(200, 200, 200),				//input
		RGB(135, 135, 135),									//toggle off
		RGB(234, 234, 234), RGB(229, 229, 229),				//nav
		RGB(229, 229, 229),									//divider
		RGB(196, 43, 28)									//danger
	};

	static const Palette DARK = {
		RGB(32, 32, 32),
		RGB(43, 43, 43), RGB(50, 50, 50), RGB(39, 39, 39), RGB(29, 29, 29),
		RGB(255, 255, 255), RGB(197, 197, 197), RGB(120, 120, 120),
		RGB(76, 194, 255), RGB(72, 178, 233), RGB(0, 0, 0),
		RGB(55, 55, 55), RGB(62, 62, 62), RGB(70, 70, 70),
		RGB(30, 30, 30), RGB(80, 80, 80),
		RGB(160, 160, 160),
		RGB(45, 45, 45), RGB(52, 52, 52),
		RGB(60, 60, 60),
		RGB(255, 153, 164)
	};

	static DWORD getBuildNumber() {
		typedef void (WINAPI *fnRtlGetNtVersionNumbers)(LPDWORD major, LPDWORD minor, LPDWORD build);
		HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
		if (ntdll) {
			fnRtlGetNtVersionNumbers f = (fnRtlGetNtVersionNumbers)GetProcAddress(ntdll, "RtlGetNtVersionNumbers");
			if (f) {
				DWORD major = 0, minor = 0, build = 0;
				f(&major, &minor, &build);
				return build & 0x0FFFFFFF;
			}
		}
		return 0;
	}

	static bool systemUsesDarkTheme() {
		DWORD value = 1, size = sizeof(value);
		if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
			L"AppsUseLightTheme", RRF_RT_REG_DWORD, NULL, &value, &size) == ERROR_SUCCESS) {
			return value == 0;
		}
		return false;
	}

	static void createFonts() {
		for (int i = 0; i < FONT_COUNT; i++) {
			if (_fonts[i]) DeleteObject(_fonts[i]);
			_fonts[i] = NULL;
		}
		//prefer Windows 11 fonts
		LPCWSTR textFace = L"Segoe UI";
		LPCWSTR iconFace = L"Segoe MDL2 Assets";
		HDC hdc = GetDC(NULL);
		LOGFONTW lf = { 0 };
		lf.lfCharSet = DEFAULT_CHARSET;
		wcscpy_s(lf.lfFaceName, L"Segoe UI Variable Text");
		bool hasVariable = false, hasFluent = false;
		EnumFontFamiliesExW(hdc, &lf, [](const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM p) -> int { *(bool*)p = true; return 0; }, (LPARAM)&hasVariable, 0);
		wcscpy_s(lf.lfFaceName, L"Segoe Fluent Icons");
		EnumFontFamiliesExW(hdc, &lf, [](const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM p) -> int { *(bool*)p = true; return 0; }, (LPARAM)&hasFluent, 0);
		ReleaseDC(NULL, hdc);
		if (hasVariable) textFace = L"Segoe UI Variable Text";
		if (hasFluent) iconFace = L"Segoe Fluent Icons";

		struct Def { int size; int weight; LPCWSTR face; };
		Def defs[FONT_COUNT] = {
			{ 14, FW_NORMAL, textFace },	//body
			{ 14, FW_SEMIBOLD, textFace },	//body strong
			{ 12, FW_NORMAL, textFace },	//caption
			{ 16, FW_SEMIBOLD, textFace },	//subtitle
			{ 26, FW_SEMIBOLD, hasVariable ? L"Segoe UI Variable Display" : textFace },	//title
			{ 36, FW_SEMIBOLD, hasVariable ? L"Segoe UI Variable Display" : textFace },	//display
			{ 16, FW_NORMAL, iconFace },	//icon
			{ 12, FW_NORMAL, iconFace },	//icon small
			{ 20, FW_NORMAL, iconFace },	//icon large
		};
		for (int i = 0; i < FONT_COUNT; i++) {
			_fonts[i] = CreateFontW(-S(defs[i].size), 0, 0, 0, defs[i].weight, FALSE, FALSE, FALSE,
				DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
				DEFAULT_PITCH | FF_DONTCARE, defs[i].face);
		}
	}

	static void updateDarkFlag() {
		if (vThemeMode == THEME_DARK) _dark = true;
		else if (vThemeMode == THEME_LIGHT) _dark = false;
		else _dark = systemUsesDarkTheme();

		if (_inputBrush) DeleteObject(_inputBrush);
		if (_bgBrush) DeleteObject(_bgBrush);
		_inputBrush = CreateSolidBrush(pal().input);
		_bgBrush = CreateSolidBrush(pal().bg);

		//dark context menus (tray menu, dropdown)
		if (_setPreferredAppMode) {
			_setPreferredAppMode(_dark ? 2 /*ForceDark*/ : 3 /*ForceLight*/);
			if (_flushMenuThemes) _flushMenuThemes();
		}
	}

	void init() {
		GdiplusStartupInput input;
		GdiplusStartup(&_gdiplusToken, &input, NULL);

		HDC hdc = GetDC(NULL);
		_dpi = GetDeviceCaps(hdc, LOGPIXELSY);
		ReleaseDC(NULL, hdc);
		if (_dpi < 96) _dpi = 96;

		_buildNumber = getBuildNumber();
		if (_buildNumber >= 18362) {
			HMODULE uxtheme = LoadLibraryExW(L"uxtheme.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
			if (uxtheme) {
				_setPreferredAppMode = (fnSetPreferredAppMode)GetProcAddress(uxtheme, MAKEINTRESOURCEA(135));
				_flushMenuThemes = (fnFlushMenuThemes)GetProcAddress(uxtheme, MAKEINTRESOURCEA(136));
				_allowDarkModeForWindow = (fnAllowDarkModeForWindow)GetProcAddress(uxtheme, MAKEINTRESOURCEA(133));
			}
		}
		createFonts();
		updateDarkFlag();
	}

	void shutdown() {
		if (_gdiplusToken) GdiplusShutdown(_gdiplusToken);
		_gdiplusToken = 0;
	}

	bool isDark() { return _dark; }
	const Palette& pal() { return _dark ? DARK : LIGHT; }
	int dpi() { return _dpi; }
	HFONT font(const FontKind& kind) { return _fonts[kind]; }

	void registerWindow(HWND hWnd) {
		_windows.insert(hWnd);
		applyWindowTheme(hWnd);
	}

	void unregisterWindow(HWND hWnd) {
		_windows.erase(hWnd);
	}

	void allowDarkMenus(HWND hWnd) {
		if (_allowDarkModeForWindow) _allowDarkModeForWindow(hWnd, true);
	}

	void applyWindowTheme(HWND hWnd) {
		allowDarkMenus(hWnd);
		BOOL dark = _dark ? TRUE : FALSE;
		//DWMWA_USE_IMMERSIVE_DARK_MODE: 20 (Windows 10 20H1+), 19 (older Windows 10)
		if (FAILED(DwmSetWindowAttribute(hWnd, 20, &dark, sizeof(dark))))
			DwmSetWindowAttribute(hWnd, 19, &dark, sizeof(dark));
		//Windows 11: caption color same as background
		COLORREF caption = pal().bg;
		DwmSetWindowAttribute(hWnd, 35 /*DWMWA_CAPTION_COLOR*/, &caption, sizeof(caption));
		COLORREF textColor = pal().text;
		DwmSetWindowAttribute(hWnd, 36 /*DWMWA_TEXT_COLOR*/, &textColor, sizeof(textColor));
	}

	void onThemeSettingChanged() {
		bool old = _dark;
		updateDarkFlag();
		for (HWND hWnd : _windows) {
			applyWindowTheme(hWnd);
			SendMessage(hWnd, WM_THEMECHANGED, 0, 0);
			RedrawWindow(hWnd, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
		}
		(void)old;
	}

	Color gc(const COLORREF& c, const BYTE& alpha) {
		return Color(alpha, GetRValue(c), GetGValue(c), GetBValue(c));
	}

	static void roundPath(GraphicsPath& path, const RectF& r, float radius) {
		float d = radius * 2;
		if (d > r.Height) d = r.Height;
		if (d > r.Width) d = r.Width;
		if (d <= 0.5f) {
			path.AddRectangle(r);
			return;
		}
		path.AddArc(r.X, r.Y, d, d, 180, 90);
		path.AddArc(r.X + r.Width - d, r.Y, d, d, 270, 90);
		path.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0, 90);
		path.AddArc(r.X, r.Y + r.Height - d, d, d, 90, 90);
		path.CloseFigure();
	}

	void fillRound(Graphics& g, const RECT& rc, const float& radius, const COLORREF& color) {
		GraphicsPath path;
		roundPath(path, RectF((REAL)rc.left, (REAL)rc.top, (REAL)(rc.right - rc.left), (REAL)(rc.bottom - rc.top)), radius);
		SolidBrush brush(gc(color));
		g.FillPath(&brush, &path);
	}

	void strokeRound(Graphics& g, const RECT& rc, const float& radius, const COLORREF& color, const float& width) {
		GraphicsPath path;
		float h = width / 2.0f;
		roundPath(path, RectF(rc.left + h, rc.top + h, (rc.right - rc.left) - width, (rc.bottom - rc.top) - width), radius);
		Pen pen(gc(color), width);
		g.DrawPath(&pen, &path);
	}

	void card(Graphics& g, const RECT& rc, const COLORREF& fill, const COLORREF& border, const float& radius) {
		fillRound(g, rc, radius, fill);
		strokeRound(g, rc, radius, border);
	}

	void fillRect(HDC hdc, const RECT& rc, const COLORREF& color) {
		SetDCBrushColor(hdc, color);
		FillRect(hdc, &rc, (HBRUSH)GetStockObject(DC_BRUSH));
	}

	void text(HDC hdc, LPCWSTR str, RECT rc, const FontKind& kind, const COLORREF& color, const UINT& flags) {
		HGDIOBJ old = SelectObject(hdc, font(kind));
		SetBkMode(hdc, TRANSPARENT);
		SetTextColor(hdc, color);
		DrawTextW(hdc, str, -1, &rc, flags | DT_NOPREFIX);
		SelectObject(hdc, old);
	}

	SIZE measure(HDC hdc, LPCWSTR str, const FontKind& kind) {
		HGDIOBJ old = SelectObject(hdc, font(kind));
		RECT rc = { 0, 0, 10000, 1000 };
		DrawTextW(hdc, str, -1, &rc, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
		SelectObject(hdc, old);
		SIZE s = { rc.right - rc.left, rc.bottom - rc.top };
		return s;
	}

	int measureHeight(HDC hdc, LPCWSTR str, const int& width, const FontKind& kind) {
		HGDIOBJ old = SelectObject(hdc, font(kind));
		RECT rc = { 0, 0, width, 1000 };
		DrawTextW(hdc, str, -1, &rc, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
		SelectObject(hdc, old);
		return rc.bottom - rc.top;
	}

	void drawToggle(Graphics& g, const RECT& rc, const bool& on, const bool& hover, const bool& enabled) {
		const Palette& p = pal();
		float h = (float)(rc.bottom - rc.top);
		float radius = h / 2.0f;
		float knob = on || hover ? h * 0.7f : h * 0.6f;
		if (!enabled) knob = h * 0.6f;
		float cy = rc.top + h / 2.0f;
		if (on) {
			fillRound(g, rc, radius, enabled ? (hover ? p.accentHover : p.accent) : p.textDisabled);
			float cx = rc.right - radius;
			SolidBrush brush(gc(enabled ? p.accentText : p.bg));
			g.FillEllipse(&brush, cx - knob / 2, cy - knob / 2, knob, knob);
		} else {
			if (hover && enabled) fillRound(g, rc, radius, p.controlHover);
			strokeRound(g, rc, radius, enabled ? p.toggleOff : p.textDisabled, (float)S(1));
			float cx = rc.left + radius;
			SolidBrush brush(gc(enabled ? p.toggleOff : p.textDisabled));
			g.FillEllipse(&brush, cx - knob / 2, cy - knob / 2, knob, knob);
		}
	}

	void drawButton(Graphics& g, HDC hdc, const RECT& rc, LPCWSTR label, LPCWSTR icon,
					const bool& primary, const bool& hover, const bool& pressed, const bool& enabled) {
		const Palette& p = pal();
		float radius = (float)S(4);
		COLORREF textColor;
		if (primary) {
			COLORREF fill = !enabled ? p.textDisabled : (pressed ? p.accentHover : (hover ? p.accentHover : p.accent));
			fillRound(g, rc, radius, fill);
			textColor = p.accentText;
		} else {
			COLORREF fill = pressed ? p.cardPressed : (hover && enabled ? p.controlHover : p.control);
			card(g, rc, fill, p.controlBorder, radius);
			textColor = enabled ? p.text : p.textDisabled;
		}
		//content: [icon] label
		int iconW = 0, gap = 0;
		SIZE ls = measure(hdc, label, FONT_BODY);
		if (icon) {
			iconW = measure(hdc, icon, FONT_ICON_SMALL).cx;
			gap = S(8);
		}
		int total = iconW + gap + ls.cx;
		int x = rc.left + ((rc.right - rc.left) - total) / 2;
		if (icon) {
			RECT ir = { x, rc.top, x + iconW, rc.bottom };
			text(hdc, icon, ir, FONT_ICON_SMALL, textColor, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
		}
		RECT tr = { x + iconW + gap, rc.top, rc.right, rc.bottom };
		text(hdc, label, tr, FONT_BODY, textColor, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
	}

	HBRUSH inputBrush() { return _inputBrush; }
	HBRUSH bgBrush() { return _bgBrush; }
}
