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

class MacroDialog : public ui::ModernWindow {
private:
	HWND listMacro = NULL;
	HWND hMacroName = NULL, hMacroContent = NULL, hSearch = NULL;
	HIMAGELIST rowHeightImageList = NULL;
	RECT nameBox = { 0 }, contentBox = { 0 }, searchBox = { 0 }, listBox = { 0 }, inputCard = { 0 };
	ui::ItemPtr addButton, deleteButton, importButton, exportButton, closeButton, autoCapsToggle, importOtherButton;

	vector<vector<Uint32>> keys;
	vector<string> macroText;
	vector<string> macroContent;
	vector<int> rowToIndex;		//list row -> index in macroText/macroContent
public:
	MacroDialog(const HINSTANCE& hInstance, const int& resourceId);
	~MacroDialog();
	virtual void fillData() override;
protected:
	void onCreate() override;
	void layout() override;
	void paintBackground(HDC hdc, Gdiplus::Graphics& g) override;
	LRESULT handleMessage(UINT msg, WPARAM wParam, LPARAM lParam, bool& handled) override;
private:
	void applyListTheme();
	void reloadList();
	void saveAndReload();
	void updateAddButtonText();
	void insertItem(const int& index, LPCWSTR macroName, LPCWSTR macroContent);

	void onSelectItem(const int& index);
	void onAddMacroButton();
	void onDeleteMacroButton();
	void onImportMacroButton();
	void onExportMacrobutton();
};
