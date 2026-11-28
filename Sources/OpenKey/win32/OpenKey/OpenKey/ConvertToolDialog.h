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

class ConvertToolDialog : public ui::ModernWindow {
private:
	ui::ItemPtr convertButton, closeButton;
protected:
	void onCreate() override;
	void layout() override;
	void paintBackground(HDC hdc, Gdiplus::Graphics& g) override;
public:
	ConvertToolDialog(const HINSTANCE& hInstance, const int& resourceId);
	~ConvertToolDialog();
public: //event
	void onSwitchButton();
	void onConvertButton();
};
