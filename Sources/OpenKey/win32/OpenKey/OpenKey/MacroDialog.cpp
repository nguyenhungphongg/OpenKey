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
#include "MacroDialog.h"
#include "stdafx.h"
#include "AppDelegate.h"
#include <commdlg.h>
#include "MacroImport.h"
#include <Uxtheme.h>
#include <algorithm>
#include <cwctype>
#include "MessageDialog.h"

#pragma comment(lib, "comctl32.lib")

using namespace ui;
using namespace Gdiplus;

#define MAX_MACRO_BUFFER 4096
#define BTN_ADD_TEXT L"Thêm"
#define BTN_UPDATE_TEXT L"Cập nhật"

#define HEADER_H	92
#define FOOTER_H	72
#define BOX_H		36

#define ID_EDIT_NAME	3001
#define ID_EDIT_CONTENT	3002
#define ID_EDIT_SEARCH	3003
#define ID_LIST			3004

MacroDialog::MacroDialog(const HINSTANCE& hInstance, const int& resourceId)
	: ModernWindow(hInstance, L"Bảng gõ tắt - OpenKey", 860, 640, true) {
	minW = 640;
	minH = 480;
}

MacroDialog::~MacroDialog() {
	if (rowHeightImageList) ImageList_Destroy(rowHeightImageList);
}

void MacroDialog::onCreate() {
	DWORD editStyle = WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL;
	hMacroName = CreateWindowExW(0, L"EDIT", L"", editStyle, 0, 0, 10, 10, hDlg, (HMENU)ID_EDIT_NAME, hInstance, NULL);
	hMacroContent = CreateWindowExW(0, L"EDIT", L"", editStyle | ES_MULTILINE | ES_AUTOVSCROLL, 0, 0, 10, 10, hDlg, (HMENU)ID_EDIT_CONTENT, hInstance, NULL);
	hSearch = CreateWindowExW(0, L"EDIT", L"", editStyle, 0, 0, 10, 10, hDlg, (HMENU)ID_EDIT_SEARCH, hInstance, NULL);
	listMacro = CreateWindowExW(0, WC_LISTVIEWW, L"",
		WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_NOCOLUMNHEADER,
		0, 0, 10, 10, hDlg, (HMENU)ID_LIST, hInstance, NULL);

	SendMessage(hMacroName, WM_SETFONT, (WPARAM)font(FONT_BODY), TRUE);
	SendMessage(hMacroContent, WM_SETFONT, (WPARAM)font(FONT_BODY), TRUE);
	SendMessage(hSearch, WM_SETFONT, (WPARAM)font(FONT_BODY), TRUE);
	SendMessage(listMacro, WM_SETFONT, (WPARAM)font(FONT_BODY), TRUE);
	SendMessage(hMacroName, EM_SETCUEBANNER, TRUE, (LPARAM)L"Ví dụ: ko");
	SendMessage(hSearch, EM_SETCUEBANNER, TRUE, (LPARAM)L"Tìm từ gõ tắt hoặc nội dung...");

	SendMessage(listMacro, LVM_SETEXTENDEDLISTVIEWSTYLE, 0, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
	//taller rows
	rowHeightImageList = ImageList_Create(1, S(34), ILC_COLOR32, 1, 0);
	ListView_SetImageList(listMacro, rowHeightImageList, LVSIL_SMALL);

	LVCOLUMN col = { 0 };
	col.mask = LVCF_FMT | LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
	col.pszText = (LPWSTR)L"Từ gõ tắt";
	col.cx = S(180);
	SendMessage(listMacro, LVM_INSERTCOLUMN, 0, (LPARAM)&col);
	col.pszText = (LPWSTR)L"Nội dung";
	col.cx = S(500);
	SendMessage(listMacro, LVM_INSERTCOLUMN, 1, (LPARAM)&col);
	applyListTheme();

	addButton = freeButton(BTN_ADD_TEXT, ICON_ADD, true, [this]() { onAddMacroButton(); });
	deleteButton = freeButton(L"Xoá", ICON_DELETE, false, [this]() { onDeleteMacroButton(); });
	importButton = freeButton(L"Nạp từ file...", ICON_DOWNLOAD, false, [this]() { onImportMacroButton(); });
	exportButton = freeButton(L"Xuất ra file...", ICON_UPLOAD, false, [this]() { onExportMacrobutton(); });
	closeButton = freeButton(L"Đóng", L"", false, [this]() { PostMessage(hDlg, WM_CLOSE, 0, 0); });
	autoCapsToggle = freeToggle(L"Tự động viết hoa theo từ gõ tắt",
		[]() { return vAutoCapsMacro ? 1 : 0; },
		[](int v) { APP_SET_DATA(vAutoCapsMacro, v ? 1 : 0); });
	importOtherButton = freeButton(L"Nhập từ EVKey / UniKey", ICON_IMPORT, false, [this]() {
		if (importMacrosFromOtherIME(hDlg)) fillData();
	});
	freeItems = { addButton, deleteButton, importButton, exportButton, closeButton, autoCapsToggle, importOtherButton };

	fillData();
	SetFocus(hMacroName);
}

void MacroDialog::applyListTheme() {
	const Palette& p = pal();
	SetWindowTheme(listMacro, isDark() ? L"DarkMode_Explorer" : L"Explorer", NULL);
	ListView_SetBkColor(listMacro, p.card);
	ListView_SetTextBkColor(listMacro, p.card);
	ListView_SetTextColor(listMacro, p.text);
	SetWindowTheme(hMacroName, isDark() ? L"DarkMode_CFD" : NULL, NULL);
	SetWindowTheme(hMacroContent, isDark() ? L"DarkMode_CFD" : NULL, NULL);
	SetWindowTheme(hSearch, isDark() ? L"DarkMode_CFD" : NULL, NULL);
	InvalidateRect(listMacro, NULL, TRUE);
}

void MacroDialog::layout() {
	int pad = S(24);
	int right = clientW - pad;

	//input card
	inputCard = { pad, S(HEADER_H), right, S(HEADER_H) + S(100) };
	int by = inputCard.top + S(44);
	int bw = S(116), gap = S(8);
	int nameW = S(170);
	nameBox = { inputCard.left + S(16), by, inputCard.left + S(16) + nameW, by + S(BOX_H) };
	int buttonsLeft = inputCard.right - S(16) - bw * 2 - gap;
	contentBox = { nameBox.right + S(12), by, buttonsLeft - S(12), by + S(BOX_H) };
	if (addButton) addButton->rc = { buttonsLeft, by, buttonsLeft + bw, by + S(BOX_H) };
	if (deleteButton) deleteButton->rc = { buttonsLeft + bw + gap, by, buttonsLeft + bw * 2 + gap, by + S(BOX_H) };

	//import from other input methods: top right
	if (importOtherButton) {
		int iw = S(220);
		importOtherButton->rc = { right - iw, S(20), right, S(20) + S(34) };
	}

	//search + list
	int sy = inputCard.bottom + S(20);
	searchBox = { pad, sy, pad + S(320), sy + S(BOX_H) };
	listBox = { pad, sy + S(BOX_H) + S(36), right, clientH - S(FOOTER_H) - S(16) };
	if (listBox.bottom < listBox.top + S(60)) listBox.bottom = listBox.top + S(60);

	//native controls inside drawn boxes (fonts again: DPI may have changed)
	HWND controls[] = { hMacroName, hMacroContent, hSearch, listMacro };
	for (HWND c : controls)
		if (c) SendMessage(c, WM_SETFONT, (WPARAM)font(FONT_BODY), FALSE);
	HDC dc = GetDC(hDlg);
	int editH = measure(dc, L"Ag", FONT_BODY).cy + S(2);
	ReleaseDC(hDlg, dc);
	auto placeEdit = [&](HWND h, const RECT& box, int leftInset) {
		if (!h) return;
		MoveWindow(h, box.left + leftInset, box.top + ((box.bottom - box.top) - editH) / 2,
			(box.right - box.left) - leftInset - S(10), editH, TRUE);
	};
	placeEdit(hMacroName, nameBox, S(10));
	placeEdit(hMacroContent, contentBox, S(10));
	placeEdit(hSearch, searchBox, S(36));
	if (listMacro) {
		MoveWindow(listMacro, listBox.left + S(1), listBox.top + S(4), (listBox.right - listBox.left) - S(2), (listBox.bottom - listBox.top) - S(8), TRUE);
		int lw = (listBox.right - listBox.left) - S(2) - S(17) - S(4);
		int c0 = S(200);
		ListView_SetColumnWidth(listMacro, 0, c0);
		ListView_SetColumnWidth(listMacro, 1, max(S(100), lw - c0));
	}

	//footer
	int fy = clientH - S(FOOTER_H);
	int fbh = S(34);
	int fby = fy + (S(FOOTER_H) - fbh) / 2;
	int fbw = S(140);
	if (closeButton) closeButton->rc = { right - S(100), fby, right, fby + fbh };
	if (exportButton) exportButton->rc = { right - S(100) - gap - fbw, fby, right - S(100) - gap, fby + fbh };
	if (importButton) importButton->rc = { right - S(100) - gap * 2 - fbw * 2, fby, right - S(100) - gap * 2 - fbw, fby + fbh };
	if (autoCapsToggle) autoCapsToggle->rc = { pad, fby, importButton ? importButton->rc.left - S(12) : right, fby + fbh };

	listRect = { 0, 0, 0, 0 }; //no setting cards in this window
}

void MacroDialog::paintBackground(HDC hdc, Graphics& g) {
	const Palette& p = pal();
	int pad = S(24);

	RECT tr = { pad, S(16), clientW - pad - S(230), S(54) };
	text(hdc, L"Bảng gõ tắt", tr, FONT_TITLE, p.text, DT_SINGLELINE | DT_LEFT | DT_VCENTER);
	RECT sr = { pad, S(54), clientW - pad, S(HEADER_H) - S(8) };
	text(hdc, L"Gõ từ viết tắt rồi nhấn dấu cách, OpenKey sẽ thay bằng nội dung đầy đủ. Chọn một dòng trong danh sách để sửa hoặc xoá.",
		sr, FONT_BODY, p.text2, DT_SINGLELINE | DT_LEFT | DT_END_ELLIPSIS);

	//input card
	card(g, inputCard, p.card, p.cardBorder, (float)S(6));
	RECT l1 = { nameBox.left, inputCard.top + S(14), nameBox.right, nameBox.top - S(6) };
	text(hdc, L"Từ gõ tắt", l1, FONT_BODY_STRONG, p.text, DT_SINGLELINE | DT_LEFT | DT_BOTTOM);
	RECT l2 = { contentBox.left, inputCard.top + S(14), contentBox.right, contentBox.top - S(6) };
	text(hdc, L"Nội dung đầy đủ", l2, FONT_BODY_STRONG, p.text, DT_SINGLELINE | DT_LEFT | DT_BOTTOM);

	HWND focus = GetFocus();
	auto drawBox = [&](const RECT& box, HWND edit) {
		bool focused = (focus == edit);
		card(g, box, p.input, focused ? p.accent : p.inputBorder, (float)S(4));
		if (focused) {
			RECT line = { box.left + S(1), box.bottom - S(2), box.right - S(1), box.bottom };
			fillRound(g, line, (float)S(1), p.accent);
		}
	};
	drawBox(nameBox, hMacroName);
	drawBox(contentBox, hMacroContent);
	drawBox(searchBox, hSearch);
	RECT si = { searchBox.left + S(10), searchBox.top, searchBox.left + S(30), searchBox.bottom };
	text(hdc, ICON_SEARCH, si, FONT_ICON_SMALL, p.text2, DT_SINGLELINE | DT_VCENTER | DT_CENTER);

	//count
	wchar_t count[64];
	if (rowToIndex.size() == macroText.size())
		wsprintfW(count, L"%d từ gõ tắt", (int)macroText.size());
	else
		wsprintfW(count, L"Tìm thấy %d / %d", (int)rowToIndex.size(), (int)macroText.size());
	RECT cr = { searchBox.right + S(16), searchBox.top, clientW - pad, searchBox.bottom };
	text(hdc, count, cr, FONT_BODY, p.text2, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);

	//list header + card
	RECT h1 = { listBox.left + S(12), listBox.top - S(28), listBox.left + S(200), listBox.top - S(4) };
	text(hdc, L"Từ gõ tắt", h1, FONT_CAPTION, p.text2, DT_SINGLELINE | DT_LEFT | DT_VCENTER);
	RECT h2 = { listBox.left + S(212), listBox.top - S(28), listBox.right, listBox.top - S(4) };
	text(hdc, L"Nội dung", h2, FONT_CAPTION, p.text2, DT_SINGLELINE | DT_LEFT | DT_VCENTER);
	card(g, listBox, p.card, p.cardBorder, (float)S(6));

	//empty state is drawn by list itself; footer
	RECT fr = { 0, clientH - S(FOOTER_H), clientW, clientH };
	fillRect(hdc, fr, p.card);
	RECT line = { 0, fr.top, clientW, fr.top + 1 };
	fillRect(hdc, line, p.divider);
}

LRESULT MacroDialog::handleMessage(UINT msg, WPARAM wParam, LPARAM lParam, bool& handled) {
	switch (msg) {
	case WM_COMMAND: {
		int id = LOWORD(wParam);
		int code = HIWORD(wParam);
		if (id == IDOK) {
			//Enter key
			if (GetFocus() != hSearch) onAddMacroButton();
			handled = true;
			return 0;
		}
		if (code == EN_SETFOCUS || code == EN_KILLFOCUS) {
			InvalidateRect(hDlg, NULL, FALSE);
		} else if (code == EN_CHANGE) {
			if ((HWND)lParam == hMacroName) {
				updateAddButtonText();
			} else if ((HWND)lParam == hSearch) {
				reloadList();
				InvalidateRect(hDlg, NULL, FALSE);
			}
		}
		break;
	}
	case WM_NOTIFY: {
		LPNMHDR hdr = (LPNMHDR)lParam;
		if (hdr->hwndFrom == listMacro && hdr->code == LVN_ITEMCHANGED) {
			NMLISTVIEW* data = (NMLISTVIEW*)lParam;
			if ((data->uNewState & LVIS_SELECTED) && !(data->uOldState & LVIS_SELECTED))
				onSelectItem(data->iItem);
			handled = true;
			return 0;
		}
		break;
	}
	case WM_THEMECHANGED:
		applyListTheme();
		break;
	}
	return 0;
}

void MacroDialog::fillData() {
	getAllMacro(keys, macroText, macroContent);
	reloadList();
	ModernWindow::fillData();
}

static wstring lowerString(const wstring& s) {
	wstring r = s;
	CharLowerBuffW(&r[0], (DWORD)r.size());
	return r;
}

void MacroDialog::reloadList() {
	wchar_t buffer[256];
	GetWindowTextW(hSearch, buffer, 256);
	wstring filter = lowerString(buffer);

	SendMessage(listMacro, WM_SETREDRAW, FALSE, 0);
	SendMessage(listMacro, LVM_DELETEALLITEMS, 0, 0);
	rowToIndex.clear();
	//newest first
	for (int i = (int)macroText.size() - 1; i >= 0; i--) {
		wstring name = utf8ToWideString(macroText[i]);
		wstring content = utf8ToWideString(macroContent[i]);
		if (!filter.empty() &&
			lowerString(name).find(filter) == wstring::npos &&
			lowerString(content).find(filter) == wstring::npos)
			continue;
		insertItem((int)rowToIndex.size(), name.c_str(), content.c_str());
		rowToIndex.push_back(i);
	}
	SendMessage(listMacro, WM_SETREDRAW, TRUE, 0);
	InvalidateRect(listMacro, NULL, TRUE);
}

void MacroDialog::saveAndReload() {
	//save
	vector<Byte> macroData;
	getMacroSaveData(macroData);
	OpenKeyHelper::setRegBinary(_T("macroData"), macroData.data(), (int)macroData.size());

	//reload data
	fillData();
}

void MacroDialog::insertItem(const int& index, LPCWSTR macroName, LPCWSTR content) {
	LV_ITEM data;
	memset(&data, 0, sizeof(data));
	data.mask = LVIF_TEXT;
	data.iItem = index;
	data.iSubItem = 0;
	data.pszText = (LPWSTR)macroName;
	SendMessage(listMacro, LVM_INSERTITEM, 0, (LPARAM)&data);
	data.iSubItem = 1;
	data.pszText = (LPWSTR)content;
	SendMessage(listMacro, LVM_SETITEM, 0, (LPARAM)&data);
}

void MacroDialog::updateAddButtonText() {
	wchar_t buffer[128];
	GetWindowTextW(hMacroName, buffer, 128);
	wstring name = buffer;
	addButton->buttonText = (!name.empty() && hasMacro(wideStringToUtf8(name))) ? BTN_UPDATE_TEXT : BTN_ADD_TEXT;
	InvalidateRect(hDlg, &addButton->rc, FALSE);
}

void MacroDialog::onSelectItem(const int& row) {
	if (row < 0 || row >= (int)rowToIndex.size()) return;
	int index = rowToIndex[row];
	SetWindowTextW(hMacroName, utf8ToWideString(macroText[index]).c_str());
	SetWindowTextW(hMacroContent, utf8ToWideString(macroContent[index]).c_str());
	updateAddButtonText();
}

void MacroDialog::onAddMacroButton() {
	TCHAR buffer[MAX_MACRO_BUFFER];
	GetWindowText(hMacroName, buffer, MAX_MACRO_BUFFER);
	wstring name = buffer;

	GetWindowText(hMacroContent, buffer, MAX_MACRO_BUFFER);
	wstring content = buffer;

	if (name.compare(L"") == 0 || content.compare(L"") == 0) {
		ui::messageBox(hDlg, _T("Bạn hãy nhập từ gõ tắt và nội dung đầy đủ!"), _T("OpenKey"), MB_OK | MB_ICONINFORMATION);
		SetFocus(name.empty() ? hMacroName : hMacroContent);
		return;
	}

	addMacro(wideStringToUtf8(name), wideStringToUtf8(content));
	SetWindowText(hMacroName, _T(""));
	SetWindowText(hMacroContent, _T(""));
	saveAndReload();
	SetFocus(hMacroName);
}

void MacroDialog::onDeleteMacroButton() {
	TCHAR buffer[MAX_MACRO_BUFFER];
	GetWindowText(hMacroName, buffer, MAX_MACRO_BUFFER);
	wstring name = buffer;

	if (name.compare(L"") == 0) {
		ui::messageBox(hDlg, _T("Bạn hãy chọn từ cần xoá trong danh sách!"), _T("OpenKey"), MB_OK | MB_ICONINFORMATION);
		return;
	}

	if (deleteMacro(wideStringToUtf8(name))) {
		saveAndReload();
		SetWindowText(hMacroName, _T(""));
		SetWindowText(hMacroContent, _T(""));
		SetFocus(hMacroName);
	}
	updateAddButtonText();
}

void MacroDialog::onImportMacroButton() {
	OPENFILENAME ofn;
	TCHAR szFile[MAX_PATH] = { 0 };
	ZeroMemory(&ofn, sizeof(ofn));
	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = hDlg;
	ofn.lpstrFile = szFile;
	ofn.nMaxFile = MAX_PATH;
	ofn.lpstrFilter = _T("Text file (*.txt)\0*.txt\0All (*.*)\0*.*\0");
	ofn.nFilterIndex = 1;
	ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;

	if (GetOpenFileName(&ofn) == TRUE) {
		int msgboxID = ui::messageBox(
			hDlg,
			_T("Bạn có muốn giữ lại dữ liệu hiện tại không?"),
			_T("Dữ liệu gõ tắt"),
			MB_ICONEXCLAMATION | MB_YESNO
		);
		wstring path = ofn.lpstrFile;
		readFromFile(wideStringToUtf8(path), msgboxID == IDYES);
		saveAndReload();
	}
}

void MacroDialog::onExportMacrobutton() {
	OPENFILENAME ofn;
	TCHAR szFile[MAX_PATH] = { 'O', 'p', 'e', 'n', 'K', 'e', 'y', 'M', 'a', 'c', 'r', 'o' };
	ZeroMemory(&ofn, sizeof(ofn));
	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = hDlg;
	ofn.lpstrFile = szFile;
	ofn.nMaxFile = MAX_PATH;
	ofn.lpstrFilter = _T("Text file (*.txt)\0*.txt\0");
	ofn.nFilterIndex = 1;
	ofn.lpstrDefExt = (LPCWSTR)L"txt";
	ofn.Flags = OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT;
	if (GetSaveFileName(&ofn) == TRUE) {
		wstring path = ofn.lpstrFile;
		saveToFile(wideStringToUtf8(path));
	}
}
