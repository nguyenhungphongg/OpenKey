/*----------------------------------------------------------
OpenKey - The Cross platform Open source Vietnamese Keyboard application.

This file is belong to the OpenKey project, Win32 version
which is released under GPL license.

Editor of one per application rule ("Cài đặt theo ứng dụng").
-----------------------------------------------------------*/
#pragma once
#include "ModernWindow.h"
#include "AppRules.h"

class AppRuleDialog : public ui::ModernWindow {
private:
	static AppRuleDialog* current;
	int ruleIndex;				//-1: new rule
	AppRule rule;
	std::function<void()> onChanged;
	wstring pickedTitle;		//title of the window chosen in "running apps"
	HWND editExe = NULL, editTitle = NULL;
	RECT exeBox = { 0 }, titleBox = { 0 };
	ui::ItemPtr pickButton, browseButton, presetButton, saveButton, cancelButton, deleteButton;
private:
	void showRunningApps();
	void browseExe();
	void showTitlePresets();
	void save();
	void remove();
protected:
	void onCreate() override;
	void layout() override;
	void paintBackground(HDC hdc, Gdiplus::Graphics& g) override;
	void onClose() override;
	LRESULT handleMessage(UINT msg, WPARAM wParam, LPARAM lParam, bool& handled) override;
public:
	AppRuleDialog(const HINSTANCE& hInstance, const int& index, std::function<void()> changed);
	//open the editor (only one at a time)
	static void open(const int& index, std::function<void()> changed);
};
