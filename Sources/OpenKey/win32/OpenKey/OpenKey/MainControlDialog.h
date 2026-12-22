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
#pragma once
#include "ModernWindow.h"

#define MAIN_PAGE_COUNT 7
#define PAGE_HOTKEYS 1
#define PAGE_IME 3
#define PAGE_APPS 4
#define PAGE_SYSTEM 5
#define PAGE_ABOUT 6
#define WM_REBUILD_APPS_PAGE (WM_APP + 11)

/**
 * Main settings window: sidebar navigation (Windows 11 style) + setting cards
 */
class MainControlDialog : public ui::ModernWindow {
private:
	vector<ui::ItemPtr> pages[MAIN_PAGE_COUNT];
	int currentPage = 0;
	int navHover = -1;
	RECT navRects[MAIN_PAGE_COUNT + 1];	//last one: exit
private:
	void buildPages();
	vector<ui::ItemPtr> buildImePage();
	vector<ui::ItemPtr> buildHotkeyPage(const vector<wstring>& tableCodes);
	vector<ui::ItemPtr> buildAppsPage();
	void rebuildAppsPage();
	void selectPage(const int& index);
	int navHitTest(const POINT& pt);
	void requestRestartAsAdmin();
protected:
	void onCreate() override;
	void layout() override;
	void paintBackground(HDC hdc, Gdiplus::Graphics& g) override;
	bool onClickBackground(const POINT& pt) override;
	void onMouseMoveBackground(const POINT& pt) override;
	LRESULT handleMessage(UINT msg, WPARAM wParam, LPARAM lParam, bool& handled) override;
public:
	MainControlDialog(const HINSTANCE& hInstance, const int& resourceId);
	virtual ~MainControlDialog();
};
