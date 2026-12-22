/*----------------------------------------------------------
OpenKey - The Cross platform Open source Vietnamese Keyboard application.

This file is belong to the OpenKey project, Win32 version
which is released under GPL license.

Modern UI: a custom drawn window with "setting cards" (Windows 11 style).
-----------------------------------------------------------*/
#include "ModernWindow.h"
#include "AppDelegate.h"
#include <windowsx.h>
#include <dwmapi.h>
#pragma comment(lib, "dwmapi.lib")

using namespace Gdiplus;

#define MODERN_WINDOW_CLASS L"OpenKeyModernWindow"
#define MODERN_POPUP_CLASS L"OpenKeyModernPopup"

//layout constants (96 dpi)
#define CARD_GAP		4
#define CARD_PAD		16
#define CARD_RADIUS		6
#define ICON_COL		40
#define SECTION_H		44
#define CONTROL_H		32
#define TOGGLE_W		40
#define TOGGLE_H		20
#define DROPDOWN_W		210
#define CHIP_W			58
#define CHIP_H			30
#define KEYBOX_W		120

namespace ui {

	/*---------------- item builders ----------------*/
	ItemPtr section(const wstring& title) {
		ItemPtr it = std::make_shared<Item>();
		it->type = ITEM_SECTION;
		it->title = title;
		return it;
	}

	ItemPtr toggle(const wstring& icon, const wstring& title, const wstring& desc,
				   std::function<int()> get, std::function<void(int)> set, std::function<bool()> enabled) {
		ItemPtr it = std::make_shared<Item>();
		it->type = ITEM_TOGGLE;
		it->icon = icon; it->title = title; it->desc = desc;
		it->get = get; it->set = set; it->enabled = enabled;
		return it;
	}

	ItemPtr dropdown(const wstring& icon, const wstring& title, const wstring& desc, const vector<wstring>& options,
					 std::function<int()> get, std::function<void(int)> set) {
		ItemPtr it = std::make_shared<Item>();
		it->type = ITEM_DROPDOWN;
		it->icon = icon; it->title = title; it->desc = desc; it->options = options;
		it->get = get; it->set = set;
		return it;
	}

	ItemPtr segment(const wstring& icon, const wstring& title, const wstring& desc, const vector<wstring>& options,
					std::function<int()> get, std::function<void(int)> set) {
		ItemPtr it = dropdown(icon, title, desc, options, get, set);
		it->type = ITEM_SEGMENT;
		return it;
	}

	ItemPtr button(const wstring& icon, const wstring& title, const wstring& desc, const wstring& buttonText,
				   std::function<void()> onClick, const bool& primary) {
		ItemPtr it = std::make_shared<Item>();
		it->type = ITEM_BUTTON;
		it->icon = icon; it->title = title; it->desc = desc; it->buttonText = buttonText;
		it->onClick = onClick; it->primary = primary;
		return it;
	}

	ItemPtr link(const wstring& icon, const wstring& title, const wstring& desc, std::function<void()> onClick) {
		ItemPtr it = std::make_shared<Item>();
		it->type = ITEM_LINK;
		it->icon = icon; it->title = title; it->desc = desc; it->onClick = onClick;
		return it;
	}

	ItemPtr hotkey(const wstring& icon, const wstring& title, const wstring& desc, int* value, const bool& hasBeep,
				   std::function<void()> onChanged) {
		ItemPtr it = std::make_shared<Item>();
		it->type = ITEM_HOTKEY;
		it->icon = icon; it->title = title; it->desc = desc;
		it->hotkey = value; it->hotkeyBeep = hasBeep; it->onHotkeyChanged = onChanged;
		return it;
	}

	ItemPtr keyBox(const wstring& icon, const wstring& title, const wstring& desc, int* value, std::function<void()> onChanged) {
		ItemPtr it = std::make_shared<Item>();
		it->type = ITEM_KEY;
		it->icon = icon; it->title = title; it->desc = desc;
		it->hotkey = value; it->onHotkeyChanged = onChanged;
		return it;
	}

	//character of a typing key (ITEM_KEY value)
	static wstring typingKeyLabel(const int& value) {
		if ((value & 0xFF) == 0) return L"Không có";
		Uint16 c = keyCodeToCharacter((Uint32)((value & 0xFF) | ((value & 0x800) ? CAPS_MASK : 0)));
		if (c == 0) return L"?";
		wchar_t s[2] = { (wchar_t)c, 0 };
		return s;
	}

	ItemPtr paragraph(const wstring& textValue) {
		ItemPtr it = std::make_shared<Item>();
		it->type = ITEM_TEXT;
		it->desc = textValue;
		return it;
	}

	ItemPtr about() {
		ItemPtr it = std::make_shared<Item>();
		it->type = ITEM_ABOUT;
		return it;
	}

	ItemPtr freeButton(const wstring& text, const wstring& icon, const bool& primary, std::function<void()> onClick) {
		ItemPtr it = std::make_shared<Item>();
		it->type = ITEM_FREE_BUTTON;
		it->buttonText = text; it->buttonIcon = icon; it->primary = primary; it->onClick = onClick;
		return it;
	}

	ItemPtr freeTile(const wstring& icon, const wstring& text, std::function<void()> onClick, const bool& danger) {
		ItemPtr it = std::make_shared<Item>();
		it->type = ITEM_FREE_TILE;
		it->icon = icon; it->title = text; it->onClick = onClick; it->primary = danger;
		return it;
	}

	ItemPtr freeToggle(const wstring& text, std::function<int()> get, std::function<void(int)> set) {
		ItemPtr it = std::make_shared<Item>();
		it->type = ITEM_FREE_TOGGLE;
		it->title = text; it->get = get; it->set = set;
		return it;
	}

	void openUrl(LPCWSTR url) {
		ShellExecuteW(NULL, L"open", url, NULL, NULL, SW_SHOWNORMAL);
	}

	wstring keyName(const unsigned short& code) {
		if (code == KEY_SPACE) return L"Space";
		if (code == 0xFE || code == 0) return L"Không có";
		if ((code >= 'A' && code <= 'Z') || (code >= '0' && code <= '9')) {
			wchar_t s[2] = { (wchar_t)code, 0 };
			return s;
		}
		switch (code) {
		case VK_CAPITAL: return L"Caps Lock";
		case VK_TAB: return L"Tab";
		case VK_RETURN: return L"Enter";
		case VK_ESCAPE: return L"Esc";
		case VK_KANJI: case 0xF3: case 0xF4: return L"半角/全角";
		case VK_CONVERT: return L"変換";
		case VK_NONCONVERT: return L"無変換";
		case VK_KANA: case 0xF2: return L"かな";
		case 0xF0: return L"英数";
		case VK_OEM_3: return L"`";
		}
		UINT scan = MapVirtualKeyW(code, MAPVK_VK_TO_VSC);
		LONG lParam = (LONG)(scan << 16);
		if ((code >= VK_PRIOR && code <= VK_DOWN) || code == VK_INSERT || code == VK_DELETE) lParam |= (1 << 24);
		wchar_t name[64] = { 0 };
		if (scan && GetKeyNameTextW(lParam, name, 64) > 0) return name;
		wchar_t s[16];
		wsprintfW(s, L"Phím %d", (int)code);
		return s;
	}

	/*---------------- ModernWindow ----------------*/
	/*------------------- help tooltip -------------------*/
	#define HELP_TIP_CLASS L"OpenKeyHelpTip"
	static HWND _tipWnd = NULL;
	static wstring _tipText;
	static int _tipDpi = 96;
	#define TIP_PAD 12
	#define TIP_MAX_W 380

	static LRESULT CALLBACK helpTipProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
		switch (msg) {
		case WM_NCHITTEST:
			return HTTRANSPARENT;
		case WM_MOUSEACTIVATE:
			return MA_NOACTIVATE;
		case WM_ERASEBKGND:
			return 1;
		case WM_PAINT: {
			int oldDpi = dpi();
			setDpi(_tipDpi);
			PAINTSTRUCT ps;
			HDC hdc = BeginPaint(hWnd, &ps);
			RECT rc;
			GetClientRect(hWnd, &rc);
			HDC mem = CreateCompatibleDC(hdc);
			HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
			HGDIOBJ old = SelectObject(mem, bmp);
			const Palette& p = pal();
			fillRect(mem, rc, p.card);
			{
				Graphics g(mem);
				g.SetSmoothingMode(SmoothingModeAntiAlias);
				RECT br = { 0, 0, rc.right - 1, rc.bottom - 1 };
				strokeRound(g, br, 0.0f, p.cardBorder);
			}
			RECT ir = { S(TIP_PAD), S(TIP_PAD), S(TIP_PAD) + S(18), S(TIP_PAD) + measure(mem, L"Ag", FONT_BODY).cy };
			text(mem, ICON_INFO, ir, FONT_ICON_SMALL, p.accent, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
			RECT tr = { S(TIP_PAD) + S(26), S(TIP_PAD), rc.right - S(TIP_PAD), rc.bottom - S(TIP_PAD) };
			text(mem, _tipText.c_str(), tr, FONT_BODY, p.text, DT_WORDBREAK | DT_LEFT | DT_NOPREFIX);
			BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
			SelectObject(mem, old);
			DeleteObject(bmp);
			DeleteDC(mem);
			EndPaint(hWnd, &ps);
			setDpi(oldDpi);
			return 0;
		}
		}
		return DefWindowProc(hWnd, msg, wParam, lParam);
	}

	void hideHelpTip() {
		if (_tipWnd) {
			DestroyWindow(_tipWnd);
			_tipWnd = NULL;
		}
	}

	void showHelpTip(HWND owner, const RECT& anchor, const wstring& textValue) {
		if (_tipWnd && _tipText == textValue) return;
		hideHelpTip();
		static bool registered = false;
		HINSTANCE inst = GetModuleHandle(NULL);
		if (!registered) {
			WNDCLASSEXW wc = { sizeof(wc) };
			wc.style = CS_DROPSHADOW;
			wc.lpfnWndProc = helpTipProc;
			wc.hInstance = inst;
			wc.hCursor = LoadCursor(NULL, IDC_ARROW);
			wc.lpszClassName = HELP_TIP_CLASS;
			RegisterClassExW(&wc);
			registered = true;
		}
		_tipText = textValue;
		_tipDpi = dpi();
		//size: wrap at TIP_MAX_W
		HDC hdc = GetDC(NULL);
		int maxText = S(TIP_MAX_W) - S(TIP_PAD) * 2 - S(26);
		SIZE one = measure(hdc, textValue.c_str(), FONT_BODY);
		int textW = min((int)one.cx + S(2), maxText);
		int textH = measureHeight(hdc, textValue.c_str(), textW, FONT_BODY);
		ReleaseDC(NULL, hdc);
		int w = textW + S(TIP_PAD) * 2 + S(26), h = textH + S(TIP_PAD) * 2;

		MONITORINFO mi = { sizeof(mi) };
		GetMonitorInfo(MonitorFromRect(&anchor, MONITOR_DEFAULTTONEAREST), &mi);
		RECT wa = mi.rcWork;
		int x = anchor.left - S(TIP_PAD);
		int y = anchor.bottom + S(6);
		if (y + h > wa.bottom) y = anchor.top - S(6) - h;
		if (x + w > wa.right) x = wa.right - w;
		if (x < wa.left) x = wa.left;
		_tipWnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE, HELP_TIP_CLASS, L"",
			WS_POPUP, x, y, w, h, owner, NULL, inst, NULL);
		if (!_tipWnd) return;
		DWORD corner = 3; //DWMWCP_ROUNDSMALL (Windows 11)
		DwmSetWindowAttribute(_tipWnd, 33, &corner, sizeof(corner));
		ShowWindow(_tipWnd, SW_SHOWNOACTIVATE);
	}

	ModernWindow::ModernWindow(const HINSTANCE& hInstance, const wstring& title, const int& w, const int& h, const bool& resizable)
		: BaseDialog(hInstance, 0) {
		windowTitle = title;
		initialW = w; initialH = h;
		minW = w * 3 / 4; minH = h * 2 / 3;
		style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
		if (resizable) style |= WS_THICKFRAME | WS_MAXIMIZEBOX;
		exStyle = WS_EX_CONTROLPARENT;
		hDlg = NULL;
	}

	ModernWindow::~ModernWindow() {
	}

	bool ModernWindow::createWindow(int x, int y, int w, int h) {
		static bool registered[2] = { false, false };
		LPCWSTR cls = popup ? MODERN_POPUP_CLASS : MODERN_WINDOW_CLASS;
		if (!registered[popup ? 1 : 0]) {
			WNDCLASSEXW wc = { sizeof(WNDCLASSEXW) };
			wc.style = popup ? CS_DROPSHADOW : 0;
			wc.lpfnWndProc = StaticWndProc;
			wc.hInstance = hInstance;
			wc.hCursor = LoadCursor(NULL, IDC_ARROW);
			wc.hIcon = LoadIcon(hInstance, MAKEINTRESOURCE(IDI_APP_ICON));
			wc.hIconSm = (HICON)LoadImage(hInstance, MAKEINTRESOURCE(IDI_APP_ICON), IMAGE_ICON,
				GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
			wc.lpszClassName = cls;
			RegisterClassExW(&wc);
			registered[popup ? 1 : 0] = true;
		}
		hDlg = CreateWindowExW(exStyle, cls, windowTitle.c_str(), style,
			x, y, w, h, ownerWnd, NULL, hInstance, this);
		return hDlg != NULL;
	}

	void ModernWindow::show() {
		//size for the monitor where the mouse is (each monitor may have its own scale)
		POINT pt;
		GetCursorPos(&pt);
		windowDpi = dpiForPoint(pt);
		setDpi(windowDpi);
		RECT rc = { 0, 0, S(initialW), S(initialH) };
		adjustWindowRect(rc, style, exStyle, windowDpi);
		int w = rc.right - rc.left, h = rc.bottom - rc.top;

		//center on that monitor
		MONITORINFO mi = { sizeof(mi) };
		GetMonitorInfo(MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY), &mi);
		RECT wa = mi.rcWork;
		if (w > wa.right - wa.left) w = wa.right - wa.left;
		if (h > wa.bottom - wa.top) h = wa.bottom - wa.top;
		int x = wa.left + ((wa.right - wa.left) - w) / 2;
		int y = wa.top + ((wa.bottom - wa.top) - h) / 2;

		if (!createWindow(x, y, w, h)) return;
		ShowWindow(hDlg, SW_SHOWNORMAL);
		UpdateWindow(hDlg);
		SetForegroundWindow(hDlg);
	}

	void ModernWindow::closeDialog() {
		if (hDlg) {
			unregisterWindow(hDlg);
			SetWindowLongPtr(hDlg, GWLP_USERDATA, 0);
			DestroyWindow(hDlg);
			hDlg = NULL;
		}
	}

	void ModernWindow::fillData() {
		if (!hDlg) return;
		relayout();
	}

	void ModernWindow::onClose() {
		AppDelegate::getInstance()->closeDialog(this);
	}

	void ModernWindow::setItems(const vector<ItemPtr>& list) {
		items = list;
		hoverItem = pressedItem = focusHotkey = NULL;
		hoverPart = pressedPart = PART_NONE;
		scrollPos = 0;
		relayout();
	}

	void ModernWindow::relayout() {
		if (!hDlg) return;
		if (windowDpi) setDpi(windowDpi);
		layout();
		HDC hdc = GetDC(hDlg);
		layoutList(hdc);
		ReleaseDC(hDlg, hdc);
		scrollTo(scrollPos);
		InvalidateRect(hDlg, NULL, FALSE);
	}

	//width of the "Xoá phím" button of a hotkey
	static int hotkeyClearWidth(HDC hdc) {
		return measure(hdc, L"Xoá phím", FONT_BODY).cx + S(48);
	}

	void ModernWindow::layout() {
		listRect = { 0, S(16), clientW, clientH };
		listPadding = S(24);
	}

	void ModernWindow::layoutList(HDC hdc) {
		int left = listRect.left + listPadding;
		int right = listRect.right - listPadding;
		int y = S(4);
		Item* prev = NULL;
		for (ItemPtr& p : items) {
			Item* it = p.get();
			if (it->visible && !it->visible()) { //hidden: no place, never painted or hit
				it->rc = { 0, 0, 0, 0 };
				it->ctrl = { 0, 0, 0, 0 };
				continue;
			}
			int pad = S(CARD_PAD);
			int textLeft = left + pad + (it->icon.empty() ? 0 : S(ICON_COL));
			int h = 0;
			switch (it->type) {
			case ITEM_SECTION: {
				int top = prev == NULL ? 0 : S(SECTION_H - 24);
				it->rc = { left, y + top, right, y + top + S(28) };
				y = it->rc.bottom + S(4);
				prev = it;
				continue;
			}
			case ITEM_TEXT: {
				int th = measureHeight(hdc, it->desc.c_str(), (right - left) - pad * 2, FONT_BODY);
				h = th + pad * 2;
				break;
			}
			case ITEM_ABOUT:
				h = S(150);
				break;
			default: {
				//control size
				int cw = 0, ch = S(CONTROL_H);
				if (it->type == ITEM_TOGGLE) {
					int stateW = max(measure(hdc, L"Đang tắt", FONT_BODY).cx, measure(hdc, L"Đang bật", FONT_BODY).cx) + S(6);
					cw = S(TOGGLE_W) + (it->showState ? S(12) + stateW : 0);
					ch = S(TOGGLE_H);
				} else if (it->type == ITEM_DROPDOWN) {
					cw = S(it->controlWidth > 0 ? it->controlWidth : DROPDOWN_W);
				} else if (it->type == ITEM_SEGMENT) {
					for (wstring& o : it->options) cw += measure(hdc, o.c_str(), FONT_BODY).cx + S(28);
				} else if (it->type == ITEM_BUTTON) {
					cw = max(S(110), (int)measure(hdc, it->buttonText.c_str(), FONT_BODY).cx + S(36));
				} else if (it->type == ITEM_LINK) {
					cw = S(20);
				} else if (it->type == ITEM_KEY) {
					cw = S(KEYBOX_W);
				}
				int hotkeyExtra = 0;
				if (it->type == ITEM_HOTKEY) {
					if (!it->options.empty()) hotkeyExtra += S(it->controlWidth > 0 ? it->controlWidth : 260) + S(8);
					if (it->onDelete) hotkeyExtra += S(CONTROL_H) + S(8);
					if (it->hotkeySwitchable) hotkeyExtra += hotkeyClearWidth(hdc) + S(TOGGLE_W) + S(20);
				}
				int textRight = (it->type == ITEM_HOTKEY) ? right - pad - hotkeyExtra : right - pad - cw - S(16);
				int textW = max(S(80), textRight - textLeft);
				int titleH = measure(hdc, L"Ag", FONT_BODY).cy;
				int descH = it->desc.empty() ? 0 : measureHeight(hdc, it->desc.c_str(), textW, FONT_CAPTION) + S(2);
				h = max(S(it->desc.empty() ? (it->showState ? 50 : 44) : 64), titleH + descH + S(it->showState ? 30 : 24));
				if (it->type == ITEM_HOTKEY) {
					h = titleH + descH + S(30) + S(CHIP_H) + S(12);
				}
				it->rc = { left, y, right, y + h };
				if (it->type == ITEM_HOTKEY) {
					int cy = y + h - pad - S(CHIP_H) + S(2);
					int cx = textLeft;
					for (int i = 0; i < 4; i++) {
						it->parts[i] = { cx, cy, cx + S(CHIP_W), cy + S(CHIP_H) };
						cx += S(CHIP_W) + S(6);
					}
					cx += S(4);
					if (it->modifiersOnly) {
						it->parts[5] = { 0 };
						cx += S(12);
					} else {
						it->parts[5] = { cx, cy, cx + S(KEYBOX_W), cy + S(CHIP_H) };	//key box
						cx += S(KEYBOX_W) + S(16);
					}
					if (it->hotkeyBeep) {
						int bw = measure(hdc, L"Âm báo", FONT_BODY).cx + S(48);
						it->parts[4] = { cx, cy, cx + bw, cy + S(CHIP_H) };
					} else {
						it->parts[4] = { 0 };
					}
					//action dropdown & delete button on the title line
					int tx = right - pad;
					int ty = y + pad - S(4);
					it->parts[7] = { 0 };
					it->ctrl = { 0 };
					if (it->onDelete) {
						it->parts[7] = { tx - S(CONTROL_H), ty, tx, ty + S(CONTROL_H) };
						tx -= S(CONTROL_H) + S(8);
					}
					it->parts[8] = it->parts[9] = { 0 };
					if (it->hotkeySwitchable) {
						int cw2 = hotkeyClearWidth(hdc);
						it->parts[9] = { tx - cw2, ty, tx, ty + S(CONTROL_H) };
						tx -= cw2 + S(12);
						int tgy = ty + (S(CONTROL_H) - S(TOGGLE_H)) / 2;
						it->parts[8] = { tx - S(TOGGLE_W), tgy, tx, tgy + S(TOGGLE_H) };
						tx -= S(TOGGLE_W) + S(8);
					}
					if (!it->options.empty()) {
						int dw = S(it->controlWidth > 0 ? it->controlWidth : 260);
						it->ctrl = { tx - dw, ty, tx, ty + S(CONTROL_H) };
					}
				} else {
					int cy = y + (h - ch) / 2;
					it->ctrl = { right - pad - cw, cy, right - pad, cy + ch };
					if (it->type == ITEM_SEGMENT) {
						int sx = it->ctrl.left;
						for (size_t i = 0; i < it->options.size() && i < 8; i++) {
							int sw = measure(hdc, it->options[i].c_str(), FONT_BODY).cx + S(28);
							it->parts[i] = { sx, cy, sx + sw, cy + ch };
							sx += sw;
						}
					}
				}
				break;
			}
			}
			if (it->type == ITEM_TEXT || it->type == ITEM_ABOUT) {
				it->rc = { left, y, right, y + h };
			}
			y += h + S(CARD_GAP);
			prev = it;
		}
		contentHeight = y + S(24);

		//free items
		for (ItemPtr& p : freeItems) {
			(void)p; //positioned by subclass layout()
		}
	}

	void ModernWindow::scrollTo(int pos) {
		int listH = listRect.bottom - listRect.top;
		int maxScroll = max(0, contentHeight - listH);
		if (pos > maxScroll) pos = maxScroll;
		if (pos < 0) pos = 0;
		if (pos != scrollPos) {
			scrollPos = pos;
			if (hDlg) InvalidateRect(hDlg, &listRect, FALSE);
		}
	}

	RECT ModernWindow::thumbRect() {
		RECT r = { 0 };
		int listH = listRect.bottom - listRect.top;
		if (contentHeight <= listH || listH <= 0) return r;
		int th = max(S(40), listH * listH / contentHeight);
		int maxScroll = contentHeight - listH;
		int ty = listRect.top + (listH - th) * scrollPos / maxScroll;
		int w = (draggingThumb || hoverPart == -1) ? S(6) : S(3);
		r = { listRect.right - S(4) - w, ty + S(2), listRect.right - S(4), ty + th - S(2) };
		return r;
	}

	void ModernWindow::paintBackground(HDC hdc, Graphics& g) {
	}

	void ModernWindow::paintList(HDC hdc, Graphics& g) {
		int saved = SaveDC(hdc);
		IntersectClipRect(hdc, listRect.left, listRect.top, listRect.right, listRect.bottom);
		g.SetClip(Rect(listRect.left, listRect.top, listRect.right - listRect.left, listRect.bottom - listRect.top));
		int dy = listRect.top - scrollPos;
		for (ItemPtr& p : items) {
			Item* it = p.get();
			if (IsRectEmpty(&it->rc) || it->rc.bottom + dy < listRect.top || it->rc.top + dy > listRect.bottom)
				continue;
			paintItem(hdc, g, it, dy);
		}
		//scrollbar
		RECT tr = thumbRect();
		if (tr.bottom > tr.top) {
			fillRound(g, tr, (float)(tr.right - tr.left) / 2.0f, pal().textDisabled);
		}
		g.ResetClip();
		RestoreDC(hdc, saved);
	}

	static RECT offset(const RECT& r, const int& dy) {
		RECT o = { r.left, r.top + dy, r.right, r.bottom + dy };
		return o;
	}

	void ModernWindow::paintItem(HDC hdc, Graphics& g, Item* it, const int& dy) {
		const Palette& p = pal();
		RECT rc = offset(it->rc, dy);
		bool enabled = it->isEnabled();
		bool hover = (hoverItem == it);
		bool pressed = (pressedItem == it && hoverItem == it);
		int pad = S(CARD_PAD);

		if (it->type == ITEM_SECTION) {
			text(hdc, it->title.c_str(), rc, FONT_BODY_STRONG, p.text, DT_SINGLELINE | DT_BOTTOM | DT_LEFT);
			return;
		}
		if (it->type == ITEM_FREE_BUTTON) {
			drawButton(g, hdc, it->rc, it->buttonText.c_str(), it->buttonIcon.empty() ? NULL : it->buttonIcon.c_str(),
				it->primary, hover, pressed, enabled);
			return;
		}
		if (it->type == ITEM_FREE_TILE) {
			RECT rc = it->rc;
			bool danger = it->primary && hover;
			card(g, rc, pressed ? p.cardPressed : (hover ? p.cardHover : p.card), p.cardBorder, (float)S(6));
			int h = rc.bottom - rc.top;
			RECT ir = { rc.left, rc.top + h * 15 / 100, rc.right, rc.top + h * 58 / 100 };
			text(hdc, it->icon.c_str(), ir, FONT_ICON_LARGE, danger ? p.danger : p.text, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
			RECT lr = { rc.left + S(4), rc.top + h * 58 / 100, rc.right - S(4), rc.bottom - h * 8 / 100 };
			text(hdc, it->title.c_str(), lr, FONT_CAPTION, danger ? p.danger : p.text2, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS);
			return;
		}
		if (it->type == ITEM_FREE_TOGGLE) {
			RECT tr = { it->rc.left, it->rc.top + (it->rc.bottom - it->rc.top - S(TOGGLE_H)) / 2, it->rc.left + S(TOGGLE_W), 0 };
			tr.bottom = tr.top + S(TOGGLE_H);
			drawToggle(g, tr, it->get() != 0, hover, enabled);
			RECT lr = { tr.right + S(12), it->rc.top, it->rc.right, it->rc.bottom };
			text(hdc, it->title.c_str(), lr, FONT_BODY, enabled ? p.text : p.textDisabled, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
			return;
		}

		//card background
		bool rowClickable = (it->type == ITEM_TOGGLE || it->type == ITEM_LINK || it->type == ITEM_DROPDOWN);
		COLORREF fill = p.card;
		if (rowClickable && enabled && hover) fill = pressed ? p.cardPressed : p.cardHover;
		card(g, rc, fill, p.cardBorder, (float)S(CARD_RADIUS));

		if (it->type == ITEM_TEXT) {
			RECT tr = { rc.left + pad, rc.top + pad, rc.right - pad, rc.bottom - pad };
			text(hdc, it->desc.c_str(), tr, FONT_BODY, p.text2, DT_WORDBREAK | DT_LEFT);
			return;
		}

		if (it->type == ITEM_ABOUT) {
			int iconSize = S(72);
			HICON hIcon = (HICON)LoadImage(hInstance, MAKEINTRESOURCE(IDI_APP_ICON), IMAGE_ICON, iconSize, iconSize, LR_DEFAULTCOLOR);
			int ix = rc.left + S(24), iy = rc.top + ((rc.bottom - rc.top) - iconSize) / 2;
			if (hIcon) {
				DrawIconEx(hdc, ix, iy, hIcon, iconSize, iconSize, 0, NULL, DI_NORMAL);
				DestroyIcon(hIcon);
			}
			int tx = ix + iconSize + S(24);
			int ty = rc.top + S(22);
			SIZE ts = measure(hdc, L"OpenKey", FONT_DISPLAY);
			RECT r1 = { tx, ty, rc.right - pad, ty + ts.cy };
			text(hdc, L"OpenKey", r1, FONT_DISPLAY, p.text, DT_SINGLELINE | DT_LEFT);
			ty += ts.cy;
			RECT r2 = { tx, ty, rc.right - pad, ty + S(22) };
			text(hdc, L"Bộ gõ Tiếng Việt nguồn mở đa nền tảng", r2, FONT_BODY, p.text2, DT_SINGLELINE | DT_LEFT | DT_END_ELLIPSIS);
			ty += S(22);
			wchar_t buffer[256];
			wsprintfW(buffer, L"Phiên bản %s cho Windows  ·  Cập nhật %s", OpenKeyHelper::getVersionString().c_str(), _T(__DATE__));
			RECT r3 = { tx, ty, rc.right - pad, ty + S(20) };
			text(hdc, buffer, r3, FONT_CAPTION, p.text2, DT_SINGLELINE | DT_LEFT | DT_END_ELLIPSIS);
			ty += S(24);
			//author badge
			LPCWSTR badge = L"Bản tùy chỉnh bởi Nguyễn Hùng Phong";
			SIZE bs = measure(hdc, badge, FONT_CAPTION);
			RECT br = { tx, ty, tx + bs.cx + S(20), ty + bs.cy + S(8) };
			fillRound(g, br, (float)(br.bottom - br.top) / 2.0f, p.accent);
			text(hdc, badge, br, FONT_CAPTION, p.accentText, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
			return;
		}

		COLORREF titleColor = enabled ? p.text : p.textDisabled;
		COLORREF descColor = enabled ? p.text2 : p.textDisabled;
		int textLeft = rc.left + pad;
		int titleH = measure(hdc, L"Ag", FONT_BODY).cy;

		//icon
		if (!it->icon.empty()) {
			RECT ir = { rc.left + pad, rc.top, rc.left + pad + S(24), rc.bottom };
			if (it->type == ITEM_HOTKEY) {
				ir.top = rc.top + pad; ir.bottom = ir.top + titleH + S(4);
			}
			text(hdc, it->icon.c_str(), ir, FONT_ICON_LARGE, titleColor, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
			textLeft += S(ICON_COL);
		}

		//title & description
		RECT ctrl = offset(it->ctrl, dy);
		int textRight = ctrl.left - S(16);
		if (it->type == ITEM_HOTKEY) {
			textRight = rc.right - pad;
			if (!it->options.empty()) textRight = ctrl.left - S(16);
			else if (it->hotkeySwitchable) textRight = it->parts[8].left - S(16);
			else if (it->onDelete) textRight = it->parts[7].left - S(16);
		}
		int descH = it->desc.empty() ? 0 : measureHeight(hdc, it->desc.c_str(), textRight - textLeft, FONT_CAPTION) + S(2);
		int blockH = titleH + descH;
		int ty = (it->type == ITEM_HOTKEY) ? rc.top + pad : rc.top + ((rc.bottom - rc.top) - blockH) / 2;
		RECT tr = { textLeft, ty, textRight, ty + titleH };
		if (!it->help.empty()) {
			//"?" right after the title
			int iconW = S(22);
			tr.right -= iconW;
			int tw = measure(hdc, it->title.c_str(), FONT_BODY).cx;
			int hx = min((int)tr.left + tw + S(4), (int)tr.right);
			RECT hr = { hx, tr.top, hx + iconW, tr.bottom };
			bool hh = hover && hoverPart == PART_HELP;
			text(hdc, ICON_HELP, hr, FONT_ICON_SMALL, hh ? p.accent : p.text2, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
			it->helpRc = { hr.left, hr.top - dy, hr.right, hr.bottom - dy };
		}
		text(hdc, it->title.c_str(), tr, FONT_BODY, titleColor, DT_SINGLELINE | DT_LEFT | DT_END_ELLIPSIS);
		if (!it->desc.empty()) {
			RECT dr = { textLeft, ty + titleH + S(2), textRight, ty + blockH };
			text(hdc, it->desc.c_str(), dr, FONT_CAPTION, descColor, DT_WORDBREAK | DT_LEFT);
		}

		//control
		switch (it->type) {
		case ITEM_TOGGLE: {
			bool on = it->get() != 0;
			RECT tg = { ctrl.right - S(TOGGLE_W), ctrl.top, ctrl.right, ctrl.bottom };
			drawToggle(g, tg, on, hover && enabled, enabled);
			if (it->showState) {
				RECT lr = { ctrl.left, ctrl.top - S(6), tg.left - S(12), ctrl.bottom + S(6) };
				text(hdc, on ? L"Đang bật" : L"Đang tắt", lr, FONT_BODY, descColor, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
			}
			break;
		}
		case ITEM_DROPDOWN: {
			bool h = hover && hoverPart == PART_CONTROL;
			card(g, ctrl, h ? p.controlHover : p.control, p.controlBorder, (float)S(4));
			int idx = it->get();
			LPCWSTR val = (idx >= 0 && idx < (int)it->options.size()) ? it->options[idx].c_str() : L"";
			RECT vr = { ctrl.left + S(12), ctrl.top, ctrl.right - S(32), ctrl.bottom };
			text(hdc, val, vr, FONT_BODY, titleColor, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
			RECT cr = { ctrl.right - S(30), ctrl.top, ctrl.right - S(10), ctrl.bottom };
			text(hdc, ICON_CHEVRON_DOWN, cr, FONT_ICON_SMALL, descColor, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
			break;
		}
		case ITEM_SEGMENT: {
			card(g, ctrl, p.control, p.controlBorder, (float)S(4));
			int idx = it->get();
			for (size_t i = 0; i < it->options.size() && i < 8; i++) {
				RECT sr = offset(it->parts[i], dy);
				bool sel = ((int)i == idx);
				bool h = hover && hoverPart == PART_SEGMENT0 + (int)i;
				if (sel) {
					RECT inner = { sr.left + S(2), sr.top + S(2), sr.right - S(2), sr.bottom - S(2) };
					fillRound(g, inner, (float)S(3), p.accent);
				} else if (h) {
					RECT inner = { sr.left + S(2), sr.top + S(2), sr.right - S(2), sr.bottom - S(2) };
					fillRound(g, inner, (float)S(3), p.controlHover);
				}
				text(hdc, it->options[i].c_str(), sr, sel ? FONT_BODY_STRONG : FONT_BODY, sel ? p.accentText : p.text,
					DT_SINGLELINE | DT_VCENTER | DT_CENTER);
			}
			break;
		}
		case ITEM_BUTTON:
			drawButton(g, hdc, ctrl, it->buttonText.c_str(), NULL, it->primary,
				hover && hoverPart == PART_CONTROL, pressed && pressedPart == PART_CONTROL, enabled);
			break;
		case ITEM_LINK:
			text(hdc, it->buttonIcon.empty() ? ICON_OPEN_LINK : it->buttonIcon.c_str(), ctrl, FONT_ICON_SMALL, descColor, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
			break;
		case ITEM_KEY: {
			bool focused = (focusHotkey == it);
			bool kh = hover && hoverPart == PART_KEYBOX;
			card(g, ctrl, p.input, focused ? p.accent : (kh ? p.text2 : p.controlBorder), (float)S(4));
			if (focused) {
				RECT line = { ctrl.left + S(4), ctrl.bottom - S(2), ctrl.right - S(4), ctrl.bottom };
				fillRound(g, line, (float)S(1), p.accent);
			}
			wstring label = focused ? L"Nhấn một phím..." : typingKeyLabel(*it->hotkey);
			text(hdc, label.c_str(), ctrl, focused ? FONT_CAPTION : FONT_BODY_STRONG, focused ? p.text2 : titleColor,
				DT_SINGLELINE | DT_VCENTER | DT_CENTER);
			break;
		}
		case ITEM_HOTKEY: {
			static LPCWSTR chipText[4] = { L"Ctrl", L"Alt", L"Win", L"Shift" };
			static int chipMask[4] = { 0x100, 0x200, 0x400, 0x800 };
			int value = *it->hotkey;
			bool keysOn = !it->hotkeySwitchable || (value & HOTKEY_DISABLED) == 0;
			for (int i = 0; i < 4; i++) {
				RECT cr = offset(it->parts[i], dy);
				bool on = (value & chipMask[i]) != 0;
				bool h = keysOn && hover && hoverPart == PART_CHIP_CTRL + i;
				if (on && keysOn) fillRound(g, cr, (float)S(4), h ? p.accentHover : p.accent);
				else if (on) fillRound(g, cr, (float)S(4), p.controlBorder);
				else card(g, cr, h ? p.controlHover : p.control, p.controlBorder, (float)S(4));
				text(hdc, chipText[i], cr, on ? FONT_BODY_STRONG : FONT_BODY,
					!keysOn ? p.textDisabled : (on ? p.accentText : p.text), DT_SINGLELINE | DT_VCENTER | DT_CENTER);
			}
			//key box
			if (!it->modifiersOnly) {
			RECT kr = offset(it->parts[5], dy);
			bool focused = (focusHotkey == it);
			bool kh = keysOn && hover && hoverPart == PART_KEYBOX;
			card(g, kr, p.input, focused ? p.accent : (kh ? p.text2 : p.controlBorder), (float)S(4));
			if (focused) {
				RECT line = { kr.left + S(4), kr.bottom - S(2), kr.right - S(4), kr.bottom };
				fillRound(g, line, (float)S(1), p.accent);
			}
			wstring label = focused ? L"Nhấn một phím..." : keyName((unsigned short)((value >> 24) & 0xFF));
			text(hdc, label.c_str(), kr, focused ? FONT_CAPTION : FONT_BODY_STRONG, focused ? p.text2 : (keysOn ? p.text : p.textDisabled),
				DT_SINGLELINE | DT_VCENTER | DT_CENTER);
			//plus signs between chips & key box
			RECT plus = { it->parts[3].right, kr.top, kr.left, kr.bottom };
			text(hdc, L"+", plus, FONT_BODY, p.text2, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
			}
			//action dropdown
			if (!it->options.empty()) {
				bool dh = hover && hoverPart == PART_CONTROL;
				card(g, ctrl, dh ? p.controlHover : p.control, p.controlBorder, (float)S(4));
				int idx = it->get ? it->get() : -1;
				LPCWSTR val = (idx >= 0 && idx < (int)it->options.size()) ? it->options[idx].c_str() : L"";
				RECT vr = { ctrl.left + S(12), ctrl.top, ctrl.right - S(32), ctrl.bottom };
				text(hdc, val, vr, FONT_BODY, p.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
				RECT cr = { ctrl.right - S(30), ctrl.top, ctrl.right - S(10), ctrl.bottom };
				text(hdc, ICON_CHEVRON_DOWN, cr, FONT_ICON_SMALL, p.text2, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
			}
			if (it->hotkeySwitchable) {
				RECT tg = offset(it->parts[8], dy);
				drawToggle(g, tg, keysOn, hover && hoverPart == PART_HOTKEY_TOGGLE, true);
				RECT cb = offset(it->parts[9], dy);
				bool empty = (value & ~(0x8000 | HOTKEY_DISABLED)) == (int)0xFE0000FE;
				drawButton(g, hdc, cb, L"Xoá phím", ICON_CLOSE, false, hover && hoverPart == PART_HOTKEY_CLEAR,
					pressedItem == it && hoverPart == PART_HOTKEY_CLEAR, !empty);
			}
			if (it->onDelete) {
				RECT dr = offset(it->parts[7], dy);
				bool dh = hover && hoverPart == PART_DELETE;
				card(g, dr, dh ? p.controlHover : p.control, p.controlBorder, (float)S(4));
				text(hdc, ICON_DELETE, dr, FONT_ICON_SMALL, dh ? p.danger : p.text2, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
			}
			//beep
			if (it->hotkeyBeep) {
				RECT br = offset(it->parts[4], dy);
				bool on = (value & 0x8000) != 0;
				bool h = hover && hoverPart == PART_CHIP_BEEP;
				RECT tg = { br.left, br.top + (S(CHIP_H) - S(TOGGLE_H)) / 2, br.left + S(TOGGLE_W), 0 };
				tg.bottom = tg.top + S(TOGGLE_H);
				drawToggle(g, tg, on, h, true);
				RECT lr = { tg.right + S(8), br.top, br.right, br.bottom };
				text(hdc, L"Âm báo", lr, FONT_BODY, p.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
			}
			break;
		}
		default:
			break;
		}
	}

	void ModernWindow::hitTest(const POINT& pt, Item*& item, int& part) {
		item = NULL;
		part = PART_NONE;
		for (ItemPtr& p : freeItems) {
			if (PtInRect(&p->rc, pt)) {
				item = p.get();
				part = PART_CONTROL;
				return;
			}
		}
		if (!PtInRect(&listRect, pt)) return;
		RECT tr = thumbRect();
		tr.left -= S(6);
		if (tr.bottom > tr.top && PtInRect(&tr, pt)) {
			part = -1; //scroll thumb
			return;
		}
		POINT cp = { pt.x, pt.y - listRect.top + scrollPos };
		for (ItemPtr& p : items) {
			Item* it = p.get();
			if (it->type == ITEM_SECTION || it->type == ITEM_TEXT || it->type == ITEM_ABOUT) continue;
			if (!PtInRect(&it->rc, cp)) continue;
			item = it;
			part = PART_ROW;
			if (it->type == ITEM_SEGMENT) {
				for (size_t i = 0; i < it->options.size() && i < 8; i++)
					if (PtInRect(&it->parts[i], cp)) part = PART_SEGMENT0 + (int)i;
			} else if (it->type == ITEM_KEY) {
				if (PtInRect(&it->ctrl, cp)) part = PART_KEYBOX;
			} else if (it->type == ITEM_HOTKEY) {
				for (int i = 0; i < 4; i++)
					if (PtInRect(&it->parts[i], cp)) part = PART_CHIP_CTRL + i;
				if (it->hotkeyBeep && PtInRect(&it->parts[4], cp)) part = PART_CHIP_BEEP;
				if (!it->modifiersOnly && PtInRect(&it->parts[5], cp)) part = PART_KEYBOX;
				if (!it->options.empty() && PtInRect(&it->ctrl, cp)) part = PART_CONTROL;
				if (it->onDelete && PtInRect(&it->parts[7], cp)) part = PART_DELETE;
				if (it->hotkeySwitchable) {
					RECT tg = it->parts[8];
					InflateRect(&tg, S(4), S(6));
					if (PtInRect(&tg, cp)) part = PART_HOTKEY_TOGGLE;
					if (PtInRect(&it->parts[9], cp)) part = PART_HOTKEY_CLEAR;
					//keys are off: chips & key box do nothing
					if ((*it->hotkey & HOTKEY_DISABLED) && part >= PART_CHIP_CTRL && part <= PART_KEYBOX) part = PART_ROW;
				}
			} else if (PtInRect(&it->ctrl, cp)) {
				part = PART_CONTROL;
			}
			if (!it->help.empty()) {
				RECT hr = it->helpRc;
				InflateRect(&hr, S(4), S(4));
				if (PtInRect(&hr, cp)) part = PART_HELP;
			}
			return;
		}
	}

	void ModernWindow::showItemHelp(Item* it) {
		if (!it || it->help.empty()) return;
		RECT hr = offset(it->helpRc, listRect.top - scrollPos);
		POINT a = { hr.left, hr.top }, b = { hr.right, hr.bottom };
		ClientToScreen(hDlg, &a);
		ClientToScreen(hDlg, &b);
		RECT anchor = { a.x, a.y, b.x, b.y };
		showHelpTip(hDlg, anchor, it->help);
	}

	void ModernWindow::showDropdown(Item* it) {
		HMENU menu = CreatePopupMenu();
		int cur = it->get();
		for (size_t i = 0; i < it->options.size(); i++) {
			MENUITEMINFOW mii = { sizeof(mii) };
			mii.fMask = MIIM_FTYPE | MIIM_STATE | MIIM_ID | MIIM_STRING;
			mii.fType = MFT_STRING | MFT_RADIOCHECK;
			mii.fState = ((int)i == cur) ? MFS_CHECKED : MFS_UNCHECKED;
			mii.wID = (UINT)(i + 1);
			mii.dwTypeData = (LPWSTR)it->options[i].c_str();
			InsertMenuItemW(menu, (UINT)i, TRUE, &mii);
		}
		RECT ctrl = offset(it->ctrl, listRect.top - scrollPos);
		POINT pt = { ctrl.left, ctrl.bottom + S(2) };
		ClientToScreen(hDlg, &pt);
		HWND hWnd = hDlg;
		UINT cmd = TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_LEFTALIGN | TPM_TOPALIGN, pt.x, pt.y, hWnd, NULL);
		DestroyMenu(menu);
		if (cmd > 0 && IsWindow(hWnd)) {
			it->set((int)cmd - 1);
		}
	}

	void ModernWindow::activate(Item* it, const int& part) {
		HWND hWnd = hDlg;
		if (part == PART_HELP) {
			showItemHelp(it);
			return;
		}
		if (!it->isEnabled()) return;
		switch (it->type) {
		case ITEM_TOGGLE:
		case ITEM_FREE_TOGGLE:
			it->set(it->get() ? 0 : 1);
			break;
		case ITEM_DROPDOWN:
			showDropdown(it);
			break;
		case ITEM_SEGMENT:
			if (part >= PART_SEGMENT0 && part < PART_SEGMENT0 + (int)it->options.size())
				it->set(part - PART_SEGMENT0);
			break;
		case ITEM_BUTTON:
			if (part == PART_CONTROL && it->onClick) it->onClick();
			break;
		case ITEM_KEY:
			if (part == PART_KEYBOX) {
				focusHotkey = (focusHotkey == it) ? NULL : it;
				SetFocus(hDlg);
			}
			break;
		case ITEM_FREE_BUTTON:
		case ITEM_FREE_TILE:
		case ITEM_LINK:
			if (it->onClick) it->onClick();
			break;
		case ITEM_HOTKEY: {
			static int chipMask[5] = { 0x100, 0x200, 0x400, 0x800, 0x8000 };
			if (part >= PART_CHIP_CTRL && part <= PART_CHIP_BEEP) {
				*it->hotkey ^= chipMask[part - PART_CHIP_CTRL];
				if (it->onHotkeyChanged) it->onHotkeyChanged();
			} else if (part == PART_KEYBOX) {
				focusHotkey = (focusHotkey == it) ? NULL : it;
				SetFocus(hDlg);
			} else if (part == PART_CONTROL && !it->options.empty()) {
				showDropdown(it);
			} else if (part == PART_DELETE && it->onDelete) {
				it->onDelete();
				return; //item list may be rebuilt
			} else if (part == PART_HOTKEY_TOGGLE) {
				*it->hotkey ^= HOTKEY_DISABLED;
				if (focusHotkey == it) focusHotkey = NULL;
				if (it->onHotkeyChanged) it->onHotkeyChanged();
			} else if (part == PART_HOTKEY_CLEAR) {
				//no key at all ("Không có"), keep the on/off state
				*it->hotkey = (int)0xFE0000FE | (*it->hotkey & HOTKEY_DISABLED);
				if (focusHotkey == it) focusHotkey = NULL;
				if (it->onHotkeyChanged) it->onHotkeyChanged();
			}
			break;
		}
		default:
			break;
		}
		if (!IsWindow(hWnd)) return; //window was closed by the action
		InvalidateRect(hWnd, NULL, FALSE);
	}

	LRESULT CALLBACK ModernWindow::StaticWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
		ModernWindow* self = NULL;
		if (msg == WM_NCCREATE) {
			self = (ModernWindow*)((CREATESTRUCT*)lParam)->lpCreateParams;
			self->hDlg = hWnd;
			SetWindowLongPtr(hWnd, GWLP_USERDATA, (LONG_PTR)self);
		} else {
			self = (ModernWindow*)GetWindowLongPtr(hWnd, GWLP_USERDATA);
		}
		if (self) return self->wndProc(msg, wParam, lParam);
		return DefWindowProc(hWnd, msg, wParam, lParam);
	}

	LRESULT ModernWindow::wndProc(UINT msg, WPARAM wParam, LPARAM lParam) {
		//all drawing / layout of this window uses the DPI of its monitor
		if (windowDpi) setDpi(windowDpi);
		bool handled = false;
		LRESULT r = handleMessage(msg, wParam, lParam, handled);
		if (handled) return r;
		HWND hWnd = hDlg;

		switch (msg) {
		case WM_CREATE: {
			windowDpi = dpiForWindow(hWnd);
			setDpi(windowDpi);
			RECT rc;
			GetClientRect(hWnd, &rc);
			clientW = rc.right; clientH = rc.bottom;
			registerWindow(hWnd);
			onCreate();
			relayout();
			return 0;
		}
		case WM_SIZE:
			clientW = LOWORD(lParam); clientH = HIWORD(lParam);
			relayout();
			return 0;
		case WM_GETMINMAXINFO: {
			MINMAXINFO* mmi = (MINMAXINFO*)lParam;
			RECT rc = { 0, 0, S(minW), S(minH) };
			adjustWindowRect(rc, style, exStyle, windowDpi ? windowDpi : dpi());
			mmi->ptMinTrackSize.x = rc.right - rc.left;
			mmi->ptMinTrackSize.y = rc.bottom - rc.top;
			return 0;
		}
		case WM_DPICHANGED: {
			//moved to a monitor with another scale, or the scale was changed in Windows settings
			int newDpi = HIWORD(wParam);
			if (newDpi != windowDpi) {
				windowDpi = newDpi;
				setDpi(windowDpi);
				RECT* suggested = (RECT*)lParam;
				SetWindowPos(hWnd, NULL, suggested->left, suggested->top,
					suggested->right - suggested->left, suggested->bottom - suggested->top,
					SWP_NOZORDER | SWP_NOACTIVATE);
			}
			relayout();
			return 0;
		}
		case WM_ERASEBKGND:
			return 1;
		case WM_PAINT: {
			PAINTSTRUCT ps;
			HDC hdc = BeginPaint(hWnd, &ps);
			HDC mem = CreateCompatibleDC(hdc);
			HBITMAP bmp = CreateCompatibleBitmap(hdc, max(1, clientW), max(1, clientH));
			HGDIOBJ oldBmp = SelectObject(mem, bmp);
			RECT all = { 0, 0, clientW, clientH };
			fillRect(mem, all, pal().bg);
			{
				Graphics g(mem);
				g.SetSmoothingMode(SmoothingModeAntiAlias);
				g.SetPixelOffsetMode(PixelOffsetModeHalf);
				paintBackground(mem, g);
				paintList(mem, g);
				for (ItemPtr& p : freeItems) paintItem(mem, g, p.get(), 0);
				paintOverlay(mem, g);
			}
			BitBlt(hdc, ps.rcPaint.left, ps.rcPaint.top, ps.rcPaint.right - ps.rcPaint.left, ps.rcPaint.bottom - ps.rcPaint.top,
				mem, ps.rcPaint.left, ps.rcPaint.top, SRCCOPY);
			SelectObject(mem, oldBmp);
			DeleteObject(bmp);
			DeleteDC(mem);
			EndPaint(hWnd, &ps);
			return 0;
		}
		case WM_MOUSEMOVE: {
			POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
			if (!trackingMouse) {
				TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hWnd, 0 };
				TrackMouseEvent(&tme);
				trackingMouse = true;
			}
			if (draggingThumb) {
				int listH = listRect.bottom - listRect.top;
				RECT tr = thumbRect();
				int th = tr.bottom - tr.top + S(4);
				int track = listH - th;
				if (track > 0)
					scrollTo(dragStartScroll + (pt.y - dragStartY) * (contentHeight - listH) / track);
				return 0;
			}
			Item* it; int part;
			hitTest(pt, it, part);
			if (it != hoverItem || part != hoverPart) {
				hoverItem = it; hoverPart = part;
				InvalidateRect(hWnd, NULL, FALSE);
				if (part == PART_HELP && it) showItemHelp(it);
				else hideHelpTip();
			}
			bool clickable = it != NULL && it->isEnabled() &&
				(it->type != ITEM_BUTTON || part == PART_CONTROL) &&
				(it->type != ITEM_SEGMENT || part >= PART_SEGMENT0) &&
				(it->type != ITEM_HOTKEY || part != PART_ROW) &&
				(it->type != ITEM_KEY || part == PART_KEYBOX);
			SetCursor(LoadCursor(NULL, clickable ? IDC_HAND : IDC_ARROW));
			if (part == PART_HELP) SetCursor(LoadCursor(NULL, IDC_HELP));
			if (!it) onMouseMoveBackground(pt);
			return 0;
		}
		case WM_SETCURSOR:
			if (LOWORD(lParam) == HTCLIENT) return TRUE; //set in WM_MOUSEMOVE
			break;
		case WM_MOUSELEAVE:
			trackingMouse = false;
			hideHelpTip();
			if (hoverItem || hoverPart) {
				hoverItem = NULL; hoverPart = PART_NONE;
				InvalidateRect(hWnd, NULL, FALSE);
			}
			return 0;
		case WM_LBUTTONDOWN: {
			POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
			SetFocus(hWnd);
			Item* it; int part;
			hitTest(pt, it, part);
			if (part == -1) {
				draggingThumb = true;
				dragStartY = pt.y;
				dragStartScroll = scrollPos;
				SetCapture(hWnd);
				return 0;
			}
			if (focusHotkey && !(it == focusHotkey && part == PART_KEYBOX)) {
				focusHotkey = NULL;
				InvalidateRect(hWnd, NULL, FALSE);
			}
			pressedItem = it; pressedPart = part;
			if (it) {
				SetCapture(hWnd);
				InvalidateRect(hWnd, NULL, FALSE);
			} else {
				onClickBackground(pt);
			}
			return 0;
		}
		case WM_LBUTTONUP: {
			POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
			if (GetCapture() == hWnd) ReleaseCapture();
			if (draggingThumb) {
				draggingThumb = false;
				InvalidateRect(hWnd, NULL, FALSE);
				return 0;
			}
			Item* it; int part;
			hitTest(pt, it, part);
			Item* pressed = pressedItem;
			int pressedP = pressedPart;
			pressedItem = NULL; pressedPart = PART_NONE;
			if (pressed && it == pressed && part == pressedP) {
				activate(it, part);
				if (!IsWindow(hWnd)) return 0;
			}
			InvalidateRect(hWnd, NULL, FALSE);
			return 0;
		}
		case WM_MOUSEWHEEL: {
			hideHelpTip();
			int delta = GET_WHEEL_DELTA_WPARAM(wParam);
			scrollTo(scrollPos - delta * S(90) / WHEEL_DELTA);
			POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
			ScreenToClient(hWnd, &pt);
			Item* it; int part;
			hitTest(pt, it, part);
			hoverItem = it; hoverPart = part;
			InvalidateRect(hWnd, NULL, FALSE);
			return 0;
		}
		case WM_GETDLGCODE:
			return DLGC_WANTALLKEYS | DLGC_WANTCHARS;
		case WM_KEYDOWN:
		case WM_SYSKEYDOWN:
			if (focusHotkey && focusHotkey->type == ITEM_KEY) {
				UINT vk = (UINT)wParam;
				if (vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU || vk == VK_LWIN || vk == VK_RWIN)
					return 0;
				if (vk == VK_ESCAPE || vk == VK_RETURN) {
					focusHotkey = NULL;
				} else {
					int code = -1;
					if (vk == VK_BACK || vk == VK_DELETE) code = 0;
					else if (vk != VK_SPACE && vk < 0x100 && keyCodeToCharacter((Uint32)vk) != 0) {
						bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
						code = (int)vk | (shift && !(vk >= 'A' && vk <= 'Z') ? 0x800 : 0);
					}
					if (code >= 0) {
						*focusHotkey->hotkey = code;
						if (focusHotkey->onHotkeyChanged) focusHotkey->onHotkeyChanged();
						focusHotkey = NULL;
					}
				}
				InvalidateRect(hWnd, NULL, FALSE);
				return 0;
			}
			if (focusHotkey) {
				UINT vk = (UINT)wParam;
				if (vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU || vk == VK_LWIN || vk == VK_RWIN)
					return 0;
				if (vk == VK_ESCAPE) {
					focusHotkey = NULL;
				} else {
					int code = -1;
					bool noModifier = !(GetKeyState(VK_CONTROL) & 0x8000) && !(GetKeyState(VK_MENU) & 0x8000) &&
						!(GetKeyState(VK_SHIFT) & 0x8000) && !(GetKeyState(VK_LWIN) & 0x8000) && !(GetKeyState(VK_RWIN) & 0x8000);
					if (vk == VK_RETURN && noModifier) {
						//Enter alone: finish without changing (avoid recording Enter by mistake)
						focusHotkey = NULL;
						InvalidateRect(hWnd, NULL, FALSE);
						return 0;
					}
					if (vk == VK_BACK || vk == VK_DELETE) code = 0xFE;
					else if (focusHotkey->anyKey && vk < 0xFE && vk != VK_PROCESSKEY && vk != VK_PACKET) code = (int)vk;
					else if (keyCodeToCharacter((Uint32)vk) != 0) code = (int)vk;
					if (code >= 0) {
						int& v = *focusHotkey->hotkey;
						if (focusHotkey->anyKey && code != 0xFE && !noModifier) {
							//record held modifiers too: user can press "Alt + Caps Lock" directly
							//(only a key without modifiers: keep the chips chosen before)
							v &= ~0xF00;
							if (GetKeyState(VK_CONTROL) & 0x8000) v |= 0x100;
							if (GetKeyState(VK_MENU) & 0x8000) { v |= 0x200; swallowAltUp = true; }
							if ((GetKeyState(VK_LWIN) & 0x8000) || (GetKeyState(VK_RWIN) & 0x8000)) v |= 0x400;
							if (GetKeyState(VK_SHIFT) & 0x8000) v |= 0x800;
						}
						v &= 0xFFFFFF00;
						v |= code;
						v &= 0x00FFFFFF;
						v |= (code << 24);
						if (focusHotkey->onHotkeyChanged) focusHotkey->onHotkeyChanged();
						focusHotkey = NULL;
					}
				}
				InvalidateRect(hWnd, NULL, FALSE);
				return 0;
			}
			if (wParam == VK_ESCAPE) {
				onClose();
				return 0;
			}
			if (wParam == VK_PRIOR) { scrollTo(scrollPos - (listRect.bottom - listRect.top) * 3 / 4); return 0; }
			if (wParam == VK_NEXT) { scrollTo(scrollPos + (listRect.bottom - listRect.top) * 3 / 4); return 0; }
			if (wParam == VK_HOME) { scrollTo(0); return 0; }
			if (wParam == VK_END) { scrollTo(contentHeight); return 0; }
			if (wParam == VK_UP) { scrollTo(scrollPos - S(40)); return 0; }
			if (wParam == VK_DOWN) { scrollTo(scrollPos + S(40)); return 0; }
			break;
		case WM_SYSKEYUP:
			//Alt was used in a captured shortcut: don't open the window menu
			if (swallowAltUp && (wParam == VK_MENU || wParam == VK_LMENU || wParam == VK_RMENU)) {
				swallowAltUp = false;
				return 0;
			}
			break;
		case WM_KILLFOCUS:
			if (focusHotkey) {
				focusHotkey = NULL;
				InvalidateRect(hWnd, NULL, FALSE);
			}
			break;
		case WM_CTLCOLOREDIT:
		case WM_CTLCOLORSTATIC:
		case WM_CTLCOLORLISTBOX: {
			HDC hdc = (HDC)wParam;
			SetTextColor(hdc, pal().text);
			SetBkColor(hdc, pal().input);
			return (LRESULT)inputBrush();
		}
		case WM_COMMAND:
			if (LOWORD(wParam) == IDCANCEL) {
				onClose();
				return 0;
			}
			break;
		case WM_CLOSE:
			onClose();
			return 0;
		case WM_DESTROY:
			hideHelpTip();
			unregisterWindow(hWnd);
			return 0;
		}
		return DefWindowProc(hWnd, msg, wParam, lParam);
	}
}
