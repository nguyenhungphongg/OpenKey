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
#include "ConvertToolDialog.h"
#include "stdafx.h"
#include "AppDelegate.h"
#include "MessageDialog.h"

using namespace ui;
using namespace Gdiplus;

#define HEADER_H 96
#define FOOTER_H 72

ConvertToolDialog::ConvertToolDialog(const HINSTANCE& hInstance, const int& resourceId)
	: ModernWindow(hInstance, L"Công cụ chuyển mã - OpenKey", 620, 700, true) {
	minW = 520;
	minH = 460;
}

ConvertToolDialog::~ConvertToolDialog() {
}

//letter case options are exclusive: 0 keep, 1 UPPER, 2 lower, 3 First letter, 4 Each Word
static int getLetterCase() {
	if (convertToolToAllCaps) return 1;
	if (convertToolToAllNonCaps) return 2;
	if (convertToolToCapsFirstLetter) return 3;
	if (convertToolToCapsEachWord) return 4;
	return 0;
}

static void setLetterCase(int index) {
	APP_SET_DATA(convertToolToAllCaps, index == 1 ? 1 : 0);
	APP_SET_DATA(convertToolToAllNonCaps, index == 2 ? 1 : 0);
	APP_SET_DATA(convertToolToCapsFirstLetter, index == 3 ? 1 : 0);
	APP_SET_DATA(convertToolToCapsEachWord, index == 4 ? 1 : 0);
	SystemTrayHelper::updateData();
}

void ConvertToolDialog::onCreate() {
	vector<wstring> tableCodes;
	for (LPCTSTR s : OpenKeyManager::getTableCode()) tableCodes.push_back(s);

	vector<ItemPtr> list;
	list.push_back(section(L"Bảng mã"));
	list.push_back(dropdown(ICON_FONT, L"Bảng mã nguồn", L"Bảng mã của văn bản bạn đã sao chép", tableCodes,
		[]() { return convertToolFromCode; },
		[](int i) { APP_SET_DATA(convertToolFromCode, i); }));
	list.push_back(dropdown(ICON_LAYERS, L"Bảng mã đích", L"Bảng mã muốn chuyển sang", tableCodes,
		[]() { return convertToolToCode; },
		[](int i) { APP_SET_DATA(convertToolToCode, i); }));
	list.push_back(button(ICON_SWITCH, L"Đảo chiều", L"Hoán đổi bảng mã nguồn và bảng mã đích", L"Đảo bảng mã",
		[this]() { onSwitchButton(); }));

	list.push_back(section(L"Tùy chọn"));
	list.push_back(dropdown(ICON_CASE_UPPER, L"Kiểu chữ", L"Đổi chữ hoa/thường cho kết quả",
		{ L"Giữ nguyên", L"CHỮ HOA", L"chữ thường", L"Hoa đầu câu", L"Hoa Mỗi Từ" },
		[]() { return getLetterCase(); },
		[](int i) { setLetterCase(i); }));
	list.push_back(toggle(ICON_ERROR, L"Loại bỏ dấu", L"Ví dụ: \"Tiếng Việt\" thành \"Tieng Viet\"",
		[]() { return convertToolRemoveMark ? 1 : 0; },
		[](int v) { APP_SET_DATA(convertToolRemoveMark, v ? 1 : 0); }));
	list.push_back(toggle(ICON_BELL, L"Thông báo khi chuyển xong", L"Hiện thông báo khi kết quả đã được lưu vào Clipboard",
		[]() { return convertToolDontAlertWhenCompleted ? 0 : 1; },
		[](int v) { APP_SET_DATA(convertToolDontAlertWhenCompleted, v ? 0 : 1); }));

	list.push_back(section(L"Chuyển mã nhanh"));
	list.push_back(hotkey(ICON_COMMAND, L"Phím chuyển mã nhanh",
		L"Sao chép văn bản, nhấn phím này để chuyển mã ngay mà không cần mở cửa sổ này",
		&convertToolHotKey, false,
		[]() { APP_SET_DATA(convertToolHotKey, convertToolHotKey); SystemTrayHelper::updateData(); }));
	setItems(list);

	convertButton = freeButton(L"Chuyển mã", ICON_REPLACE, true, [this]() { onConvertButton(); });
	closeButton = freeButton(L"Đóng", L"", false, [this]() { PostMessage(hDlg, WM_CLOSE, 0, 0); });
	freeItems = { convertButton, closeButton };
	relayout();
}

void ConvertToolDialog::layout() {
	listRect = { 0, S(HEADER_H), clientW, clientH - S(FOOTER_H) };
	listPadding = S(24);
	int bh = S(34), bw = S(130);
	int y = clientH - S(FOOTER_H) + (S(FOOTER_H) - bh) / 2;
	if (closeButton) closeButton->rc = { clientW - S(24) - bw, y, clientW - S(24), y + bh };
	if (convertButton) convertButton->rc = { clientW - S(24) - bw * 2 - S(8), y, clientW - S(24) - bw - S(8), y + bh };
}

void ConvertToolDialog::paintBackground(HDC hdc, Graphics& g) {
	const Palette& p = pal();
	RECT tr = { S(24), S(18), clientW - S(24), S(56) };
	text(hdc, L"Công cụ chuyển mã", tr, FONT_TITLE, p.text, DT_SINGLELINE | DT_LEFT | DT_VCENTER);
	RECT sr = { S(24), S(56), clientW - S(24), S(HEADER_H) - S(8) };
	text(hdc, L"Sao chép văn bản cần chuyển, bấm \"Chuyển mã\" rồi dán kết quả vào nơi bạn muốn.",
		sr, FONT_BODY, p.text2, DT_WORDBREAK | DT_LEFT);
	//footer
	RECT fr = { 0, clientH - S(FOOTER_H), clientW, clientH };
	fillRect(hdc, fr, p.card);
	RECT line = { 0, fr.top, clientW, fr.top + 1 };
	fillRect(hdc, line, p.divider);
}

void ConvertToolDialog::onSwitchButton() {
	int temp = convertToolFromCode;
	APP_SET_DATA(convertToolFromCode, convertToolToCode);
	APP_SET_DATA(convertToolToCode, temp);
	fillData();
}

void ConvertToolDialog::onConvertButton() {
	if (OpenKeyHelper::quickConvert()) {
		//alert when complete
		if (!convertToolDontAlertWhenCompleted) {
			TCHAR msg[256];
			LoadString(hInstance, IDS_STRING_CONVERT_COMPLETED, msg, 256);
			ui::messageBox(hDlg, msg, _T("OpenKey"), MB_OK);
		}
	}
}
