/*----------------------------------------------------------
OpenKey - The Cross platform Open source Vietnamese Keyboard application.

This file is belong to the OpenKey project, Win32 version
which is released under GPL license.

Keys of the custom input type ("Tự định nghĩa").
-----------------------------------------------------------*/
#pragma once
#include "ModernWindow.h"

class CustomInputDialog : public ui::ModernWindow {
private:
	static CustomInputDialog* current;
	ui::ItemPtr closeButton, resetButton;
protected:
	void onCreate() override;
	void layout() override;
	void paintBackground(HDC hdc, Gdiplus::Graphics& g) override;
	void onClose() override;
public:
	CustomInputDialog(const HINSTANCE& hInstance);
	//open the editor (only one at a time)
	static void open();
};
