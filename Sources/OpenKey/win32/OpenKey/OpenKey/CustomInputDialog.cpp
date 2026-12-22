/*----------------------------------------------------------
OpenKey - The Cross platform Open source Vietnamese Keyboard application.

This file is belong to the OpenKey project, Win32 version
which is released under GPL license.

Keys of the custom input type ("Tự định nghĩa").
-----------------------------------------------------------*/
#include "stdafx.h"
#include "CustomInputDialog.h"
#include "MessageDialog.h"

using namespace ui;
using namespace Gdiplus;

#define HEADER_H	84
#define FOOTER_H	68

CustomInputDialog* CustomInputDialog::current = NULL;

void CustomInputDialog::open() {
	if (current) {
		current->bringOnTop();
		return;
	}
	current = new CustomInputDialog(GetModuleHandle(NULL));
	current->show();
}

CustomInputDialog::CustomInputDialog(const HINSTANCE& hInstance)
	: ModernWindow(hInstance, L"Kiểu gõ tự định nghĩa - OpenKey", 620, 720, true) {
	minW = 520;
	minH = 480;
}

void CustomInputDialog::onCreate() {
	struct Action { LPCWSTR icon, title, desc; };
	static const Action ACTIONS[CUSTOM_INPUT_ACTION_COUNT] = {
		{ L"", L"Dấu sắc", L"á" }, { L"", L"Dấu huyền", L"à" }, { L"", L"Dấu hỏi", L"ả" },
		{ L"", L"Dấu ngã", L"ã" }, { L"", L"Dấu nặng", L"ạ" },
		{ L"", L"Xoá dấu", L"Bỏ dấu thanh của từ" },
		{ L"", L"Dấu mũ", L"â ê ô (như phím 6 của VNI)" },
		{ L"", L"Dấu móc", L"ơ ư (như phím 7 của VNI)" },
		{ L"", L"Dấu trăng", L"ă (như phím 8 của VNI)" },
		{ L"", L"Dấu móc hoặc trăng", L"ă ơ ư tuỳ nguyên âm (như phím w của Telex)" },
		{ L"", L"Chữ đ", L"Gõ sau chữ d (như dd của Telex, 9 của VNI)" },
		{ L"", L"Mũ cho a", L"â (như aa của Telex)" },
		{ L"", L"Mũ cho e", L"ê (như ee của Telex)" },
		{ L"", L"Mũ cho o", L"ô (như oo của Telex)" },
	};
	static const int GROUP_START[3] = { 0, 6, 10 };
	static const LPCWSTR GROUP_TITLE[3] = { L"Dấu thanh", L"Dấu mũ, móc, trăng", L"Chữ đ và nguyên âm có mũ" };

	vector<ItemPtr> list;
	list.push_back(section(L"Mẫu"));
	ItemPtr preset = dropdown(ICON_SWATCH, L"Bắt đầu từ mẫu", L"Chép các phím của một kiểu gõ có sẵn rồi sửa tiếp",
		{ L"Telex", L"VNI", L"VIQR" },
		[]() { return -1; },
		[this](int i) {
			memcpy(vCustomInputKeys, vCustomInputPresets[i], sizeof(vCustomInputKeys));
			saveCustomInputKeys();
			InvalidateRect(hDlg, NULL, FALSE);
		});
	preset->help = L"Chọn một kiểu gõ có sẵn để chép toàn bộ phím của nó vào bảng bên dưới, sau đó đổi những phím bạn muốn.";
	list.push_back(preset);
	int group = 0;
	for (int a = 0; a < CUSTOM_INPUT_ACTION_COUNT; a++) {
		if (group < 3 && a == GROUP_START[group]) {
			list.push_back(section(GROUP_TITLE[group]));
			group++;
		}
		list.push_back(keyBox(ICON_KEYBOARD, ACTIONS[a].title, ACTIONS[a].desc, &vCustomInputKeys[a], []() { saveCustomInputKeys(); }));
	}
	setItems(list);

	resetButton = freeButton(L"Xoá hết phím", ICON_DELETE, false, [this]() {
		if (ui::messageBox(hDlg, L"Bỏ trống tất cả các phím của kiểu gõ tự định nghĩa?", L"OpenKey", MB_YESNO | MB_ICONQUESTION) != IDYES)
			return;
		memset(vCustomInputKeys, 0, sizeof(vCustomInputKeys));
		saveCustomInputKeys();
		InvalidateRect(hDlg, NULL, FALSE);
	});
	closeButton = freeButton(L"Xong", L"", true, [this]() { PostMessage(hDlg, WM_CLOSE, 0, 0); });
	freeItems = { resetButton, closeButton };
	relayout();
}

void CustomInputDialog::layout() {
	int pad = S(24);
	listRect = { 0, S(HEADER_H), clientW, clientH - S(FOOTER_H) };
	listPadding = pad;
	int right = clientW - pad;
	int fbh = S(34), fy = clientH - S(FOOTER_H) + (S(FOOTER_H) - fbh) / 2, bw = S(110);
	if (closeButton) closeButton->rc = { right - bw, fy, right, fy + fbh };
	if (resetButton) resetButton->rc = { pad, fy, pad + S(150), fy + fbh };
}

void CustomInputDialog::paintBackground(HDC hdc, Graphics& g) {
	const Palette& p = pal();
	int pad = S(24);
	RECT tr = { pad, S(14), clientW - pad, S(48) };
	text(hdc, L"Kiểu gõ tự định nghĩa", tr, FONT_TITLE, p.text, DT_SINGLELINE | DT_LEFT | DT_VCENTER);
	RECT sr = { pad, S(48), clientW - pad, S(HEADER_H) - S(4) };
	text(hdc, L"Bấm vào ô phím rồi nhấn phím muốn dùng (giữ Shift để dùng ký hiệu như ? ~ ^), Backspace để bỏ trống. "
		L"Phím chữ chỉ có tác dụng khi gõ trong một từ; ký hiệu chỉ đặt dấu khi từ chưa có dấu.",
		sr, FONT_CAPTION, p.text2, DT_WORDBREAK | DT_LEFT);

	RECT fr = { 0, clientH - S(FOOTER_H), clientW, clientH };
	fillRect(hdc, fr, p.card);
	RECT line = { 0, fr.top, clientW, fr.top + 1 };
	fillRect(hdc, line, p.divider);
}

void CustomInputDialog::onClose() {
	current = NULL;
	closeDialog();
	delete this;
}
