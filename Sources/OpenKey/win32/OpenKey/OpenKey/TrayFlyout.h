/*----------------------------------------------------------
OpenKey - The Cross platform Open source Vietnamese Keyboard application.

This file is belong to the OpenKey project, Win32 version
which is released under GPL license.

Modern tray menu: a Windows 11 style flyout shown when user right-clicks the tray icon.
-----------------------------------------------------------*/
#pragma once
#include "ModernWindow.h"

class TrayFlyout : public ui::ModernWindow {
private:
	vector<ui::ItemPtr> actionButtons;
	int footerH = 0;
private:
	void hideFlyout();
	void runAction(std::function<void()> action);
protected:
	void onCreate() override;
	void layout() override;
	void paintBackground(HDC hdc, Gdiplus::Graphics& g) override;
	void paintOverlay(HDC hdc, Gdiplus::Graphics& g) override;
	void onClose() override;
	LRESULT handleMessage(UINT msg, WPARAM wParam, LPARAM lParam, bool& handled) override;
public:
	TrayFlyout(const HINSTANCE& hInstance);
	void showAtCursor();
	bool isVisible();
};
