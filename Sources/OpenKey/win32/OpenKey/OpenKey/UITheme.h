/*----------------------------------------------------------
OpenKey - The Cross platform Open source Vietnamese Keyboard application.

This file is belong to the OpenKey project, Win32 version
which is released under GPL license.

Modern UI: theme (light/dark), DPI, fonts and drawing helpers.
-----------------------------------------------------------*/
#pragma once
#include "stdafx.h"
#include <objidl.h>
#include <gdiplus.h>

//vThemeMode
#define THEME_SYSTEM	0
#define THEME_LIGHT		1
#define THEME_DARK		2

//Segoe MDL2 Assets / Segoe Fluent Icons glyphs
#define ICON_KEYBOARD		L"\xE765"
#define ICON_EDIT			L"\xE70F"
#define ICON_SETTINGS		L"\xE713"
#define ICON_INFO			L"\xE946"
#define ICON_SWITCH			L"\xE8AB"
#define ICON_CHEVRON_DOWN	L"\xE70D"
#define ICON_CHEVRON_RIGHT	L"\xE76C"
#define ICON_ADD			L"\xE710"
#define ICON_DELETE			L"\xE74D"
#define ICON_DOWNLOAD		L"\xE896"
#define ICON_UPLOAD			L"\xE898"
#define ICON_GLOBE			L"\xE774"
#define ICON_COLOR			L"\xE790"
#define ICON_SEARCH			L"\xE721"
#define ICON_REFRESH		L"\xE72C"
#define ICON_OPEN_LINK		L"\xE8A7"
#define ICON_CODE			L"\xE943"
#define ICON_POWER			L"\xE7E8"
#define ICON_SPELL			L"\xE73E"
#define ICON_APPS			L"\xE71D"
#define ICON_LIGHTNING		L"\xE945"
#define ICON_SHIELD			L"\xEA18"
#define ICON_MAIL			L"\xE715"
#define ICON_HOME			L"\xE80F"
#define ICON_PEOPLE			L"\xE716"
#define ICON_RESET			L"\xE777"
#define ICON_FONT			L"\xE8D2"
#define ICON_TOOL			L"\xE90F"
#define ICON_KEY			L"\xE8D7"
#define ICON_GAME			L"\xE7FC"

namespace ui {
	struct Palette {
		COLORREF bg;
		COLORREF card, cardHover, cardPressed, cardBorder;
		COLORREF text, text2, textDisabled;
		COLORREF accent, accentHover, accentText;
		COLORREF control, controlHover, controlBorder;
		COLORREF input, inputBorder;
		COLORREF toggleOff;
		COLORREF navHover, navSelected;
		COLORREF divider;
		COLORREF danger;
	};

	enum FontKind {
		FONT_BODY = 0,
		FONT_BODY_STRONG,
		FONT_CAPTION,
		FONT_SUBTITLE,
		FONT_TITLE,
		FONT_DISPLAY,
		FONT_ICON,
		FONT_ICON_SMALL,
		FONT_ICON_LARGE,
		FONT_COUNT
	};

	void init();					//call once at startup (after settings are loaded)
	void shutdown();

	bool isDark();
	const Palette& pal();

	int dpi();								//DPI used for drawing now (set per window)
	void setDpi(int value);					//switch current DPI (fonts are cached per DPI)
	int dpiForWindow(HWND hWnd);
	int dpiForMonitor(HMONITOR monitor);
	int dpiForPoint(const POINT& pt);
	void adjustWindowRect(RECT& rc, const DWORD& style, const DWORD& exStyle, const int& dpiValue);
	inline int S(const int& v) { return MulDiv(v, dpi(), 96); }
	HFONT font(const FontKind& kind);

	//window theme
	void registerWindow(HWND hWnd);
	void unregisterWindow(HWND hWnd);
	void applyWindowTheme(HWND hWnd);
	void onThemeSettingChanged();	//system theme changed or vThemeMode changed: refresh all windows & menus
	void allowDarkMenus(HWND hWnd);

	//drawing helpers
	Gdiplus::Color gc(const COLORREF& c, const BYTE& alpha = 255);
	void fillRound(Gdiplus::Graphics& g, const RECT& rc, const float& radius, const COLORREF& color);
	void strokeRound(Gdiplus::Graphics& g, const RECT& rc, const float& radius, const COLORREF& color, const float& width = 1.0f);
	void card(Gdiplus::Graphics& g, const RECT& rc, const COLORREF& fill, const COLORREF& border, const float& radius);
	void fillRect(HDC hdc, const RECT& rc, const COLORREF& color);
	void text(HDC hdc, LPCWSTR str, RECT rc, const FontKind& kind, const COLORREF& color, const UINT& flags);
	SIZE measure(HDC hdc, LPCWSTR str, const FontKind& kind);
	int measureHeight(HDC hdc, LPCWSTR str, const int& width, const FontKind& kind);

	//OpenKey is running with administrator rights
	bool isElevated();
	//small "Admin" pill, vertically centered at centerY; return its width (0 if not elevated)
	int drawAdminBadge(Gdiplus::Graphics& g, HDC hdc, const int& x, const int& centerY, const int& height);

	//controls
	void drawToggle(Gdiplus::Graphics& g, const RECT& rc, const bool& on, const bool& hover, const bool& enabled);
	void drawButton(Gdiplus::Graphics& g, HDC hdc, const RECT& rc, LPCWSTR label, LPCWSTR icon,
					const bool& primary, const bool& hover, const bool& pressed, const bool& enabled);

	//brush for WM_CTLCOLOREDIT/WM_CTLCOLORLISTBOX
	HBRUSH inputBrush();
	HBRUSH bgBrush();
}
