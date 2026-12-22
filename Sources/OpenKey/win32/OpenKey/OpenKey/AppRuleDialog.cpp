/*----------------------------------------------------------
OpenKey - The Cross platform Open source Vietnamese Keyboard application.

This file is belong to the OpenKey project, Win32 version
which is released under GPL license.

Editor of one per application rule ("Cài đặt theo ứng dụng").
-----------------------------------------------------------*/
#include "AppRuleDialog.h"
#include "AppDelegate.h"
#include <commdlg.h>
#include <dwmapi.h>
#include <set>
#include <shellapi.h>
#include "MessageDialog.h"

using namespace ui;
using namespace Gdiplus;

#define HEADER_H	92
#define FOOTER_H	72
#define BOX_H		36

AppRuleDialog* AppRuleDialog::current = NULL;

void AppRuleDialog::open(const int& index, std::function<void()> changed) {
	if (current) {
		current->bringOnTop();
		return;
	}
	current = new AppRuleDialog(GetModuleHandle(NULL), index, changed);
	current->show();
}

AppRuleDialog::AppRuleDialog(const HINSTANCE& hInstance, const int& index, std::function<void()> changed)
	: ModernWindow(hInstance, index < 0 ? L"Thêm ứng dụng - OpenKey" : L"Sửa ứng dụng - OpenKey", 640, 640, true) {
	ruleIndex = index;
	onChanged = changed;
	if (index >= 0 && index < (int)vAppRules.size()) rule = vAppRules[index];
	minW = 560;
	minH = 560;
}

void AppRuleDialog::onCreate() {
	DWORD editStyle = WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL;
	editExe = CreateWindowExW(0, L"EDIT", rule.exe.c_str(), editStyle, 0, 0, 10, 10, hDlg, NULL, hInstance, NULL);
	editTitle = CreateWindowExW(0, L"EDIT", rule.title.c_str(), editStyle, 0, 0, 10, 10, hDlg, NULL, hInstance, NULL);
	SendMessage(editExe, EM_SETCUEBANNER, TRUE, (LPARAM)L"Ví dụ: chrome.exe");
	SendMessage(editTitle, EM_SETCUEBANNER, TRUE, (LPARAM)L"Để trống: áp dụng cho cả ứng dụng");

	vector<wstring> tableCodes, inputTypes;
	tableCodes.push_back(L"Mặc định");
	inputTypes.push_back(L"Mặc định");
	for (LPCTSTR s : OpenKeyManager::getTableCode()) tableCodes.push_back(s);
	for (LPCTSTR s : OpenKeyManager::getInputType()) inputTypes.push_back(s);

	vector<ItemPtr> list;
	list.push_back(section(L"Cách OpenKey hoạt động trong ứng dụng này"));
	list.push_back(dropdown(ICON_GLOBE, L"Tiếng Việt", L"Bật hoặc tắt gõ tiếng Việt khi dùng ứng dụng này",
		{ L"Mặc định", L"Bật (V)", L"Tắt (E)" },
		[this]() { return rule.language == APP_RULE_DEFAULT ? 0 : (rule.language ? 1 : 2); },
		[this](int i) { rule.language = (i == 0) ? APP_RULE_DEFAULT : (i == 1 ? 1 : 0); }));
	list.push_back(dropdown(ICON_FONT, L"Bảng mã", L"Bảng mã dùng riêng cho ứng dụng này", tableCodes,
		[this]() { return rule.codeTable + 1; },
		[this](int i) { rule.codeTable = i - 1; }));
	list.push_back(dropdown(ICON_KEYBOARD, L"Kiểu gõ", L"Kiểu gõ dùng riêng cho ứng dụng này", inputTypes,
		[this]() { return rule.inputType + 1; },
		[this](int i) { rule.inputType = i - 1; }));
	setItems(list);

	pickButton = freeButton(L"Ứng dụng đang mở", ICON_APPS, false, [this]() { showRunningApps(); });
	browseButton = freeButton(L"Duyệt...", L"", false, [this]() { browseExe(); });
	presetButton = freeButton(L"Mẫu có sẵn", ICON_CHEVRON_DOWN, false, [this]() { showTitlePresets(); });
	saveButton = freeButton(L"Lưu", L"", true, [this]() { save(); });
	cancelButton = freeButton(L"Hủy", L"", false, [this]() { PostMessage(hDlg, WM_CLOSE, 0, 0); });
	freeItems = { pickButton, browseButton, presetButton, saveButton, cancelButton };
	if (ruleIndex >= 0) {
		deleteButton = freeButton(L"Xoá", ICON_DELETE, false, [this]() { remove(); });
		freeItems.push_back(deleteButton);
	}
	relayout();
	SetFocus(editExe);
}

void AppRuleDialog::layout() {
	int pad = S(24);
	int right = clientW - pad;
	int gap = S(8);
	int y1 = S(HEADER_H) + S(26);
	int pickW = S(190), browseW = S(96), presetW = S(150);
	exeBox = { pad, y1, right - pickW - browseW - gap * 2, y1 + S(BOX_H) };
	if (pickButton) pickButton->rc = { exeBox.right + gap, y1, exeBox.right + gap + pickW, y1 + S(BOX_H) };
	if (browseButton) browseButton->rc = { right - browseW, y1, right, y1 + S(BOX_H) };
	int y2 = exeBox.bottom + S(40);
	titleBox = { pad, y2, right - presetW - gap, y2 + S(BOX_H) };
	if (presetButton) presetButton->rc = { right - presetW, y2, right, y2 + S(BOX_H) };

	HDC dc = GetDC(hDlg);
	int editH = measure(dc, L"Ag", FONT_BODY).cy + S(2);
	ReleaseDC(hDlg, dc);
	auto place = [&](HWND h, const RECT& box) {
		if (!h) return;
		SendMessage(h, WM_SETFONT, (WPARAM)font(FONT_BODY), FALSE);
		MoveWindow(h, box.left + S(10), box.top + ((box.bottom - box.top) - editH) / 2, (box.right - box.left) - S(20), editH, TRUE);
	};
	place(editExe, exeBox);
	place(editTitle, titleBox);

	listRect = { 0, titleBox.bottom + S(56), clientW, clientH - S(FOOTER_H) };
	listPadding = pad;

	int fbh = S(34), fy = clientH - S(FOOTER_H) + (S(FOOTER_H) - fbh) / 2, bw = S(110);
	if (cancelButton) cancelButton->rc = { right - bw, fy, right, fy + fbh };
	if (saveButton) saveButton->rc = { right - bw * 2 - gap, fy, right - bw - gap, fy + fbh };
	if (deleteButton) deleteButton->rc = { pad, fy, pad + bw, fy + fbh };
}

void AppRuleDialog::paintBackground(HDC hdc, Graphics& g) {
	const Palette& p = pal();
	int pad = S(24);
	RECT tr = { pad, S(16), clientW - pad, S(54) };
	text(hdc, ruleIndex < 0 ? L"Thêm ứng dụng" : L"Sửa ứng dụng", tr, FONT_TITLE, p.text, DT_SINGLELINE | DT_LEFT | DT_VCENTER);
	RECT sr = { pad, S(54), clientW - pad, S(HEADER_H) - S(8) };
	text(hdc, L"Chọn ứng dụng, đặt cách OpenKey hoạt động trong ứng dụng đó rồi bấm Lưu.", sr, FONT_BODY, p.text2,
		DT_SINGLELINE | DT_LEFT | DT_END_ELLIPSIS);

	RECT l1 = { pad, exeBox.top - S(26), clientW - pad, exeBox.top - S(4) };
	text(hdc, L"Ứng dụng (tên file .exe)", l1, FONT_BODY_STRONG, p.text, DT_SINGLELINE | DT_LEFT | DT_BOTTOM);
	RECT l2 = { pad, titleBox.top - S(26), clientW - pad, titleBox.top - S(4) };
	text(hdc, L"Tiêu đề cửa sổ (không bắt buộc)", l2, FONT_BODY_STRONG, p.text, DT_SINGLELINE | DT_LEFT | DT_BOTTOM);
	RECT hint = { pad, titleBox.bottom + S(6), clientW - pad, titleBox.bottom + S(48) };
	text(hdc, L"Để trống: cả ứng dụng. Có nhập: chỉ các cửa sổ có tiêu đề khớp: * là chuỗi bất kỳ, ? là một ký tự, ; ngăn cách các mẫu (ví dụ: *YouTube*;*Facebook*).",
		hint, FONT_CAPTION, p.text2, DT_WORDBREAK | DT_LEFT);

	HWND focus = GetFocus();
	auto drawBox = [&](const RECT& box, HWND edit) {
		bool focused = (focus == edit);
		card(g, box, p.input, focused ? p.accent : p.inputBorder, (float)S(4));
		if (focused) {
			RECT line = { box.left + S(1), box.bottom - S(2), box.right - S(1), box.bottom };
			fillRound(g, line, (float)S(1), p.accent);
		}
	};
	drawBox(exeBox, editExe);
	drawBox(titleBox, editTitle);

	RECT fr = { 0, clientH - S(FOOTER_H), clientW, clientH };
	fillRect(hdc, fr, p.card);
	RECT line = { 0, fr.top, clientW, fr.top + 1 };
	fillRect(hdc, line, p.divider);
}

LRESULT AppRuleDialog::handleMessage(UINT msg, WPARAM wParam, LPARAM lParam, bool& handled) {
	if (msg == WM_COMMAND) {
		int code = HIWORD(wParam);
		if (code == EN_SETFOCUS || code == EN_KILLFOCUS) InvalidateRect(hDlg, NULL, FALSE);
		if (LOWORD(wParam) == IDOK) { save(); handled = true; }
	}
	return 0;
}

void AppRuleDialog::onClose() {
	current = NULL;
	closeDialog();
	delete this;
}

struct RunningWindow {
	wstring exe, title;
	HWND hWnd;
};

static wstring processPathOfWindow(HWND hWnd) {
	DWORD pid = 0;
	GetWindowThreadProcessId(hWnd, &pid);
	wstring path;
	HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
	if (h) {
		wchar_t buffer[MAX_PATH];
		DWORD len = MAX_PATH;
		if (QueryFullProcessImageNameW(h, 0, buffer, &len)) path = buffer;
		CloseHandle(h);
	}
	return path;
}

//small icon of a window: from the window itself, its class, then its exe file. Caller destroys it.
static HICON iconOfWindow(HWND hWnd) {
	const WPARAM kinds[] = { ICON_SMALL2, ICON_SMALL, ICON_BIG };
	for (WPARAM kind : kinds) {
		DWORD_PTR result = 0;
		if (SendMessageTimeoutW(hWnd, WM_GETICON, kind, 0, SMTO_ABORTIFHUNG | SMTO_BLOCK, 50, &result) && result)
			return CopyIcon((HICON)result);
	}
	HICON classIcon = (HICON)GetClassLongPtrW(hWnd, GCLP_HICONSM);
	if (!classIcon) classIcon = (HICON)GetClassLongPtrW(hWnd, GCLP_HICON);
	if (classIcon) return CopyIcon(classIcon);
	wstring path = processPathOfWindow(hWnd);
	SHFILEINFOW info = { 0 };
	if (!path.empty() && SHGetFileInfoW(path.c_str(), 0, &info, sizeof(info), SHGFI_ICON | SHGFI_SMALLICON))
		return info.hIcon;
	return NULL;
}

//32 bit bitmap with alpha, for a menu item
static HBITMAP iconToMenuBitmap(HICON icon, const int& size) {
	BITMAPINFO bi = { 0 };
	bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bi.bmiHeader.biWidth = size;
	bi.bmiHeader.biHeight = -size;
	bi.bmiHeader.biPlanes = 1;
	bi.bmiHeader.biBitCount = 32;
	bi.bmiHeader.biCompression = BI_RGB;
	void* bits = NULL;
	HDC dc = CreateCompatibleDC(NULL);
	HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
	if (!bmp) { DeleteDC(dc); return NULL; }
	HGDIOBJ old = SelectObject(dc, bmp);
	DrawIconEx(dc, 0, 0, icon, size, size, 0, NULL, DI_NORMAL);
	GdiFlush();
	SelectObject(dc, old);
	DeleteDC(dc);
	//old icons without alpha channel: make drawn pixels opaque
	DWORD* px = (DWORD*)bits;
	bool hasAlpha = false;
	for (int i = 0; i < size * size; i++) if (px[i] & 0xFF000000) { hasAlpha = true; break; }
	if (!hasAlpha)
		for (int i = 0; i < size * size; i++) if (px[i] & 0x00FFFFFF) px[i] |= 0xFF000000;
	return bmp;
}

static BOOL CALLBACK collectWindow(HWND hWnd, LPARAM lParam) {
	vector<RunningWindow>* list = (vector<RunningWindow>*)lParam;
	if (!IsWindowVisible(hWnd) || GetWindow(hWnd, GW_OWNER) != NULL) return TRUE;
	if (GetWindowLongPtr(hWnd, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) return TRUE;
	BOOL cloaked = FALSE;
	DwmGetWindowAttribute(hWnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked));
	if (cloaked) return TRUE;
	wchar_t title[256] = { 0 };
	if (GetWindowTextW(hWnd, title, 256) == 0) return TRUE;
	DWORD pid = 0;
	GetWindowThreadProcessId(hWnd, &pid);
	if (pid == GetCurrentProcessId()) return TRUE;
	wstring exe = appRuleExeOfWindow(hWnd);
	if (exe.empty()) return TRUE;
	list->push_back({ exe, title, hWnd });
	return TRUE;
}

void AppRuleDialog::showRunningApps() {
	vector<RunningWindow> windows;
	EnumWindows(collectWindow, (LPARAM)&windows);
	if (windows.empty()) {
		ui::messageBox(hDlg, L"Không tìm thấy ứng dụng nào đang mở.", L"OpenKey", MB_OK | MB_ICONINFORMATION);
		return;
	}
	HMENU menu = CreatePopupMenu();
	vector<HBITMAP> bitmaps;
	int iconSize = S(16);
	for (size_t i = 0; i < windows.size() && i < 40; i++) {
		wstring t = windows[i].title;
		if (t.size() > 60) t = t.substr(0, 57) + L"...";
		wstring label = windows[i].exe + L"\t" + t;
		AppendMenuW(menu, MF_STRING, i + 1, label.c_str());
		HICON icon = iconOfWindow(windows[i].hWnd);
		if (icon) {
			HBITMAP bmp = iconToMenuBitmap(icon, iconSize);
			DestroyIcon(icon);
			if (bmp) {
				bitmaps.push_back(bmp);
				MENUITEMINFOW mii = { sizeof(mii) };
				mii.fMask = MIIM_BITMAP;
				mii.hbmpItem = bmp;
				SetMenuItemInfoW(menu, (UINT)(i + 1), FALSE, &mii);
			}
		}
	}
	RECT rc = pickButton->rc;
	POINT pt = { rc.left, rc.bottom + S(2) };
	ClientToScreen(hDlg, &pt);
	HWND hWnd = hDlg;
	UINT cmd = TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_LEFTALIGN | TPM_TOPALIGN, pt.x, pt.y, hWnd, NULL);
	DestroyMenu(menu);
	for (HBITMAP bmp : bitmaps) DeleteObject(bmp);
	if (cmd > 0 && IsWindow(hWnd)) {
		SetWindowTextW(editExe, windows[cmd - 1].exe.c_str());
		pickedTitle = windows[cmd - 1].title;
	}
}

void AppRuleDialog::browseExe() {
	wchar_t file[MAX_PATH] = { 0 };
	OPENFILENAMEW ofn = { sizeof(ofn) };
	ofn.hwndOwner = hDlg;
	ofn.lpstrFile = file;
	ofn.nMaxFile = MAX_PATH;
	ofn.lpstrFilter = L"Ứng dụng (*.exe)\0*.exe\0Tất cả (*.*)\0*.*\0";
	ofn.lpstrTitle = L"Chọn ứng dụng";
	ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;
	if (!GetOpenFileNameW(&ofn)) return;
	wstring name = file;
	size_t slash = name.find_last_of(L"\\/");
	if (slash != wstring::npos) name = name.substr(slash + 1);
	CharLowerBuffW(&name[0], (DWORD)name.size());
	SetWindowTextW(editExe, name.c_str());
}

void AppRuleDialog::showTitlePresets() {
	vector<wstring> values;
	vector<wstring> labels;
	values.push_back(L"");
	labels.push_back(L"Để trống: cả ứng dụng");
	if (!pickedTitle.empty()) {
		values.push_back(pickedTitle);
		labels.push_back(L"Đúng tiêu đề: " + pickedTitle);
		//"Video - YouTube - Google Chrome" -> "*YouTube*" (part before the app name)
		size_t dash = pickedTitle.rfind(L" - ");
		if (dash != wstring::npos && dash > 0) {
			wstring head = pickedTitle.substr(0, dash);
			size_t dash2 = head.rfind(L" - ");
			wstring part = (dash2 != wstring::npos) ? head.substr(dash2 + 3) : head;
			values.push_back(L"*" + part + L"*");
			labels.push_back(L"Chứa: *" + part + L"*");
		}
	}
	static LPCWSTR examples[] = { L"*YouTube*", L"*Facebook*;*Messenger*", L"*Visual Studio Code*", L"*.txt*" };
	for (LPCWSTR e : examples) {
		values.push_back(e);
		labels.push_back(wstring(L"Ví dụ: ") + e);
	}
	HMENU menu = CreatePopupMenu();
	for (size_t i = 0; i < labels.size(); i++) {
		wstring l = labels[i];
		if (l.size() > 70) l = l.substr(0, 67) + L"...";
		AppendMenuW(menu, MF_STRING, i + 1, l.c_str());
		if (i == 0) AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
	}
	RECT rc = presetButton->rc;
	POINT pt = { rc.left, rc.bottom + S(2) };
	ClientToScreen(hDlg, &pt);
	HWND hWnd = hDlg;
	UINT cmd = TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_LEFTALIGN | TPM_TOPALIGN, pt.x, pt.y, hWnd, NULL);
	DestroyMenu(menu);
	if (cmd > 0 && IsWindow(hWnd)) SetWindowTextW(editTitle, values[cmd - 1].c_str());
}

static wstring readEdit(HWND h) {
	wchar_t buffer[512] = { 0 };
	GetWindowTextW(h, buffer, 512);
	wstring s = buffer;
	size_t a = s.find_first_not_of(L" \t");
	if (a == wstring::npos) return L"";
	size_t b = s.find_last_not_of(L" \t");
	return s.substr(a, b - a + 1);
}

void AppRuleDialog::save() {
	wstring exe = readEdit(editExe);
	if (exe.empty()) {
		ui::messageBox(hDlg, L"Bạn hãy chọn hoặc nhập tên ứng dụng (file .exe).", L"OpenKey", MB_OK | MB_ICONINFORMATION);
		SetFocus(editExe);
		return;
	}
	CharLowerBuffW(&exe[0], (DWORD)exe.size());
	if (exe.size() < 4 || exe.substr(exe.size() - 4) != L".exe") exe += L".exe";
	rule.exe = exe;
	rule.title = readEdit(editTitle);
	if (rule.language == APP_RULE_DEFAULT && rule.codeTable == APP_RULE_DEFAULT && rule.inputType == APP_RULE_DEFAULT) {
		ui::messageBox(hDlg, L"Bạn chưa thay đổi gì: hãy chọn Tiếng Việt, Bảng mã hoặc Kiểu gõ cho ứng dụng này.", L"OpenKey", MB_OK | MB_ICONINFORMATION);
		return;
	}
	//same application + same title pattern: replace the old rule
	int existing = -1;
	for (size_t i = 0; i < vAppRules.size(); i++) {
		if ((int)i != ruleIndex && vAppRules[i].exe == rule.exe && _wcsicmp(vAppRules[i].title.c_str(), rule.title.c_str()) == 0)
			existing = (int)i;
	}
	if (existing >= 0) {
		if (ui::messageBox(hDlg, L"Ứng dụng này (cùng tiêu đề) đã có trong danh sách. Thay thế cài đặt cũ?", L"OpenKey",
			MB_YESNO | MB_ICONQUESTION) != IDYES) return;
		vAppRules[existing] = rule;
		if (ruleIndex >= 0) vAppRules.erase(vAppRules.begin() + ruleIndex);
	} else if (ruleIndex >= 0 && ruleIndex < (int)vAppRules.size()) {
		vAppRules[ruleIndex] = rule;
	} else {
		vAppRules.push_back(rule);
	}
	appRulesSave();
	appRulesRefresh();
	if (onChanged) onChanged();
	PostMessage(hDlg, WM_CLOSE, 0, 0);
}

void AppRuleDialog::remove() {
	if (ruleIndex < 0 || ruleIndex >= (int)vAppRules.size()) return;
	if (ui::messageBox(hDlg, L"Xoá cài đặt của ứng dụng này?", L"OpenKey", MB_YESNO | MB_ICONQUESTION) != IDYES) return;
	vAppRules.erase(vAppRules.begin() + ruleIndex);
	appRulesSave();
	appRulesRefresh();
	if (onChanged) onChanged();
	PostMessage(hDlg, WM_CLOSE, 0, 0);
}
