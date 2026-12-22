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

//Lucide icons (https://lucide.dev, ISC license), font "OpenKey Icons" embedded in the resources (IDR_ICON_FONT)
#define ICON_KEYBOARD       L"\xE284"	//keyboard
#define ICON_EDIT           L"\xE1F9"	//pencil
#define ICON_SETTINGS       L"\xE154"	//settings
#define ICON_INFO           L"\xE0F9"	//info
#define ICON_SWITCH         L"\xE24A"	//arrow-left-right
#define ICON_CHEVRON_DOWN   L"\xE06D"	//chevron-down
#define ICON_CHEVRON_RIGHT  L"\xE06F"	//chevron-right
#define ICON_ADD            L"\xE13D"	//plus
#define ICON_DELETE         L"\xE18E"	//trash-2
#define ICON_DOWNLOAD       L"\xE0B2"	//download
#define ICON_UPLOAD         L"\xE19E"	//upload
#define ICON_GLOBE          L"\xE0E8"	//globe
#define ICON_COLOR          L"\xE1DD"	//palette
#define ICON_SEARCH         L"\xE151"	//search
#define ICON_REFRESH        L"\xE145"	//refresh-cw
#define ICON_OPEN_LINK      L"\xE0B9"	//external-link
#define ICON_CODE           L"\xE093"	//code
#define ICON_POWER          L"\xE140"	//power
#define ICON_SPELL          L"\xE49A"	//spell-check
#define ICON_APPS           L"\xE0FF"	//layout-grid
#define ICON_LIGHTNING      L"\xE1B4"	//zap
#define ICON_SHIELD         L"\xE158"	//shield
#define ICON_MAIL           L"\xE10F"	//mail
#define ICON_HOME           L"\xE0F5"	//house
#define ICON_PEOPLE         L"\xE1A4"	//users
#define ICON_RESET          L"\xE148"	//rotate-ccw
#define ICON_FONT           L"\xE198"	//type
#define ICON_TOOL           L"\xE1B1"	//wrench
#define ICON_KEY            L"\xE4A3"	//key-round
#define ICON_GAME           L"\xE0DF"	//gamepad-2
#define ICON_LANGUAGES      L"\xE0FE"	//languages
#define ICON_COMMAND        L"\xE09A"	//command
#define ICON_MECHANISM      L"\xE0A9"	//cpu
#define ICON_HELP           L"\xE082"	//circle-help
#define ICON_MONITOR        L"\xE11D"	//monitor
#define ICON_ROCKET         L"\xE286"	//rocket
#define ICON_BELL           L"\xE059"	//bell
#define ICON_EYE_OFF        L"\xE0BB"	//eye-off
#define ICON_SPARKLES       L"\xE412"	//sparkles
#define ICON_CURSOR         L"\xE265"	//text-cursor-input
#define ICON_UNDO           L"\xE2A1"	//undo-2
#define ICON_CLIPBOARD      L"\xE085"	//clipboard
#define ICON_BOOK           L"\xE05F"	//book-open
#define ICON_CASE_UPPER     L"\xE3DA"	//case-upper
#define ICON_WINDOW         L"\xE426"	//app-window
#define ICON_IMPORT         L"\xE0C5"	//file-input
#define ICON_WARNING        L"\xE193"	//triangle-alert
#define ICON_SUCCESS        L"\xE226"	//circle-check
#define ICON_ERROR          L"\xE084"	//circle-x
#define ICON_THEME          L"\xE2B2"	//sun-moon
#define ICON_IMAGE          L"\xE0F6"	//image
#define ICON_LAYERS         L"\xE529"	//layers
#define ICON_SLIDERS        L"\xE29A"	//sliders-horizontal
#define ICON_BAN            L"\xE051"	//ban
#define ICON_FUNCTION       L"\xE22D"	//square-function
#define ICON_KEYBOARD_OFF   L"\xE5DE"	//keyboard-off
#define ICON_SWATCH         L"\xE59F"	//swatch-book
#define ICON_REPLACE        L"\xE3DB"	//replace
#define ICON_LOG_OUT        L"\xE10E"	//log-out
#define ICON_CLOSE          L"\xE1B2"	//x
#define ICON_CHECK          L"\xE06C"	//check
#define ICON_LETTERS        L"\xE587"	//a-large-small
#define ICON_MAP_PIN        L"\xE111"	//map-pin
#define ICON_PAUSE          L"\xE07F"	//circle-pause
#define ICON_MOVE           L"\xE121"	//move
#define ICON_GAUGE          L"\xE1BF"	//gauge
#define ICON_START_LINE     L"\xE457"	//arrow-left-to-line
#define ICON_END_LINE       L"\xE459"	//arrow-right-to-line
#define ICON_BOOKMARK       L"\xE060"	//bookmark
#define ICON_TOGGLE         L"\xE18B"	//toggle-left
#define ICON_COMPASS        L"\xE09B"	//compass
#define ICON_STORE          L"\xE15B"	//shopping-bag
#define ICON_HEART          L"\xE0F2"	//heart
#define ICON_SCISSORS       L"\xE14E"	//scissors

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
