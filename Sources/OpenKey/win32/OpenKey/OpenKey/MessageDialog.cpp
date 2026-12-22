/*----------------------------------------------------------
OpenKey - The Cross platform Open source Vietnamese Keyboard application.

This file is belong to the OpenKey project, Win32 version
which is released under GPL license.

Message dialog with the app style (instead of MessageBox / TaskDialog).
-----------------------------------------------------------*/
#include "stdafx.h"
#include "MessageDialog.h"
#include <windowsx.h>

using namespace Gdiplus;

namespace ui {
	#define MSG_W			480		//96 dpi
	#define MSG_PAD			24
	#define MSG_ICON		40
	#define MSG_FOOTER_H	68
	#define MSG_CHOICE_GAP	6
	#define MSG_BUTTON_H	34

	class MessageDialog : public ModernWindow {
	private:
		MessageOptions& opt;
		vector<ItemPtr> buttonItems;
		vector<RECT> choiceRects;
		int hoverChoice = -1;
		RECT iconRect = { 0 }, headingRect = { 0 }, textRect = { 0 }, footerTextRect = { 0 };
	public:
		bool done = false;
		int result;
	private:
		int textLeft() { return S(MSG_PAD) + (opt.icon != MSG_NONE ? S(MSG_ICON) + S(16) : 0); }

		int choiceHeight(HDC hdc, const MessageChoice& c, int width) {
			int h = measure(hdc, L"Ag", FONT_BODY).cy;
			if (!c.desc.empty()) h += S(2) + measureHeight(hdc, c.desc.c_str(), width, FONT_CAPTION);
			return h + S(20);
		}

		void finish(int id) {
			if (done) return;
			result = id;
			done = true;
			ShowWindow(hDlg, SW_HIDE);
		}

		int choiceAt(const POINT& pt) {
			for (size_t i = 0; i < choiceRects.size(); i++)
				if (PtInRect(&choiceRects[i], pt) && opt.choices[i].enabled) return (int)i;
			return -1;
		}

		COLORREF iconColor() {
			const Palette& p = pal();
			switch (opt.icon) {
			case MSG_WARNING: return isDark() ? RGB(252, 196, 25) : RGB(196, 120, 0);
			case MSG_ERROR: return p.danger;
			case MSG_SUCCESS: return isDark() ? RGB(108, 203, 95) : RGB(16, 124, 16);
			default: return p.accent;
			}
		}

		LPCWSTR iconGlyph() {
			switch (opt.icon) {
			case MSG_WARNING: return ICON_WARNING;
			case MSG_ERROR: return ICON_ERROR;
			case MSG_QUESTION: return ICON_HELP;
			case MSG_SUCCESS: return ICON_SUCCESS;
			default: return ICON_INFO;
			}
		}
	protected:
		void onCreate() override {
			for (MessageButton& b : opt.buttons) {
				int id = b.id;
				buttonItems.push_back(freeButton(b.text, L"", b.primary, [this, id]() { finish(id); }));
			}
			freeItems = buttonItems;
			relayout();
		}

		void layout() override {
			HDC hdc = GetDC(hDlg);
			int pad = S(MSG_PAD);
			int left = textLeft(), right = clientW - pad;
			int y = pad;
			iconRect = { pad, y, pad + S(MSG_ICON), y + S(MSG_ICON) };
			if (!opt.heading.empty()) {
				int h = measureHeight(hdc, opt.heading.c_str(), right - left, FONT_SUBTITLE);
				headingRect = { left, y, right, y + h };
				y += h + S(8);
			} else {
				headingRect = { 0 };
			}
			if (!opt.text.empty()) {
				int h = measureHeight(hdc, opt.text.c_str(), right - left, FONT_BODY);
				//single line text without heading: center with the icon
				if (opt.heading.empty() && h < S(MSG_ICON)) y += (S(MSG_ICON) - h) / 2;
				textRect = { left, y, right, y + h };
				y += h;
			} else {
				textRect = { 0 };
			}
			choiceRects.clear();
			if (!opt.choices.empty()) {
				y += S(14);
				for (MessageChoice& c : opt.choices) {
					int h = choiceHeight(hdc, c, right - left - S(48));
					choiceRects.push_back({ left, y, right, y + h });
					y += h + S(MSG_CHOICE_GAP);
				}
				y -= S(MSG_CHOICE_GAP);
			}
			if (!opt.footer.empty()) {
				y += S(14);
				int h = measureHeight(hdc, opt.footer.c_str(), right - left - S(22), FONT_CAPTION);
				footerTextRect = { left + S(22), y, right, y + h };
				y += h;
			} else {
				footerTextRect = { 0 };
			}
			ReleaseDC(hDlg, hdc);

			listRect = { 0 };
			int fy = clientH - S(MSG_FOOTER_H) + (S(MSG_FOOTER_H) - S(MSG_BUTTON_H)) / 2;
			int x = right;
			HDC dc = GetDC(hDlg);
			for (int i = (int)buttonItems.size() - 1; i >= 0; i--) {
				int bw = max(S(96), (int)measure(dc, buttonItems[i]->buttonText.c_str(), FONT_BODY).cx + S(36));
				buttonItems[i]->rc = { x - bw, fy, x, fy + S(MSG_BUTTON_H) };
				x -= bw + S(8);
			}
			ReleaseDC(hDlg, dc);
		}

		void paintBackground(HDC hdc, Graphics& g) override {
			const Palette& p = pal();
			if (opt.icon != MSG_NONE) {
				COLORREF c = iconColor();
				SolidBrush brush(gc(c, isDark() ? 48 : 30));
				g.FillEllipse(&brush, (INT)iconRect.left, (INT)iconRect.top, (INT)(iconRect.right - iconRect.left), (INT)(iconRect.bottom - iconRect.top));
				text(hdc, iconGlyph(), iconRect, FONT_ICON_LARGE, c, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
			}
			if (!opt.heading.empty())
				text(hdc, opt.heading.c_str(), headingRect, FONT_SUBTITLE, p.text, DT_WORDBREAK | DT_LEFT | DT_NOPREFIX);
			if (!opt.text.empty())
				text(hdc, opt.text.c_str(), textRect, FONT_BODY, opt.heading.empty() ? p.text : p.text2, DT_WORDBREAK | DT_LEFT | DT_NOPREFIX);
			for (size_t i = 0; i < choiceRects.size(); i++) {
				MessageChoice& c = opt.choices[i];
				RECT rc = choiceRects[i];
				bool selected = (opt.choice == (int)i);
				bool hover = (hoverChoice == (int)i);
				card(g, rc, hover ? p.cardHover : p.card, selected ? p.accent : p.cardBorder, (float)S(6));
				//radio
				int r = S(18);
				int cy = rc.top + S(10) + measure(hdc, L"Ag", FONT_BODY).cy / 2;
				RECT rr = { rc.left + S(14), cy - r / 2, rc.left + S(14) + r, cy + r / 2 };
				Pen pen(gc(c.enabled ? (selected ? p.accent : p.text2) : p.textDisabled), (REAL)S(1) * 1.5f);
				g.DrawEllipse(&pen, (INT)rr.left, (INT)rr.top, (INT)r, (INT)r);
				if (selected) {
					SolidBrush dot(gc(p.accent));
					int d = S(8);
					g.FillEllipse(&dot, (INT)(rr.left + (r - d) / 2), (INT)(rr.top + (r - d) / 2), (INT)d, (INT)d);
				}
				int tx = rr.right + S(14);
				int th = measure(hdc, L"Ag", FONT_BODY).cy;
				RECT tr = { tx, rc.top + S(10), rc.right - S(12), rc.top + S(10) + th };
				text(hdc, c.title.c_str(), tr, selected ? FONT_BODY_STRONG : FONT_BODY, c.enabled ? p.text : p.textDisabled,
					DT_SINGLELINE | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
				if (!c.desc.empty()) {
					RECT dr = { tx, tr.bottom + S(2), rc.right - S(12), rc.bottom - S(8) };
					text(hdc, c.desc.c_str(), dr, FONT_CAPTION, c.enabled ? p.text2 : p.textDisabled, DT_WORDBREAK | DT_LEFT | DT_NOPREFIX);
				}
			}
			if (!opt.footer.empty()) {
				RECT ir = { footerTextRect.left - S(22), footerTextRect.top, footerTextRect.left, footerTextRect.top + measure(hdc, L"Ag", FONT_CAPTION).cy };
				text(hdc, ICON_INFO, ir, FONT_ICON_SMALL, p.text2, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
				text(hdc, opt.footer.c_str(), footerTextRect, FONT_CAPTION, p.text2, DT_WORDBREAK | DT_LEFT | DT_NOPREFIX);
			}
			RECT fr = { 0, clientH - S(MSG_FOOTER_H), clientW, clientH };
			fillRect(hdc, fr, p.card);
			RECT line = { 0, fr.top, clientW, fr.top + 1 };
			fillRect(hdc, line, p.divider);
		}

		bool onClickBackground(const POINT& pt) override {
			int i = choiceAt(pt);
			if (i >= 0) {
				opt.choice = i;
				InvalidateRect(hDlg, NULL, FALSE);
				return true;
			}
			return false;
		}

		void onMouseMoveBackground(const POINT& pt) override {
			int i = choiceAt(pt);
			if (i >= 0) SetCursor(LoadCursor(NULL, IDC_HAND));
			if (i != hoverChoice) {
				hoverChoice = i;
				InvalidateRect(hDlg, NULL, FALSE);
			}
		}

		LRESULT handleMessage(UINT msg, WPARAM wParam, LPARAM lParam, bool& handled) override {
			if (msg == WM_KEYDOWN && wParam == VK_RETURN) {
				for (MessageButton& b : opt.buttons)
					if (b.primary) { finish(b.id); handled = true; return 0; }
				if (!opt.buttons.empty()) finish(opt.buttons[0].id);
				handled = true;
			} else if (msg == WM_KEYDOWN && (wParam == VK_UP || wParam == VK_DOWN) && !opt.choices.empty()) {
				int n = (int)opt.choices.size();
				int i = opt.choice;
				for (int k = 0; k < n; k++) {
					i = (i + (wParam == VK_DOWN ? 1 : n - 1)) % n;
					if (opt.choices[i].enabled) break;
				}
				opt.choice = i;
				InvalidateRect(hDlg, NULL, FALSE);
				handled = true;
			} else if (msg == WM_MOUSELEAVE && hoverChoice >= 0) {
				hoverChoice = -1;
				InvalidateRect(hDlg, NULL, FALSE);
			}
			return 0;
		}

		void onClose() override {
			finish(opt.cancelId);
		}
	public:
		MessageDialog(MessageOptions& options)
			: ModernWindow(GetModuleHandle(NULL), options.windowTitle, MSG_W, 200, false), opt(options) {
			result = options.cancelId;
			style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN;
		}

		//measure the content for this DPI and show centered on the owner (or on the monitor with the mouse)
		bool open(HWND owner) {
			ownerWnd = owner;
			RECT anchor;
			if (owner && IsWindowVisible(owner) && !IsIconic(owner)) {
				GetWindowRect(owner, &anchor);
				windowDpi = dpiForWindow(owner);
			} else {
				POINT pt;
				GetCursorPos(&pt);
				windowDpi = dpiForPoint(pt);
				MONITORINFO mi = { sizeof(mi) };
				GetMonitorInfo(MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY), &mi);
				anchor = mi.rcWork;
			}
			setDpi(windowDpi);
			//content height
			HDC hdc = GetDC(NULL);
			int w = S(MSG_W);
			int textW = w - S(MSG_PAD) - textLeft();
			int h = S(MSG_PAD);
			int body = 0;
			if (!opt.heading.empty()) body += measureHeight(hdc, opt.heading.c_str(), textW, FONT_SUBTITLE) + S(8);
			if (!opt.text.empty()) body += measureHeight(hdc, opt.text.c_str(), textW, FONT_BODY);
			for (MessageChoice& c : opt.choices) body += choiceHeight(hdc, c, textW - S(48)) + S(MSG_CHOICE_GAP);
			if (!opt.choices.empty()) body += S(14) - S(MSG_CHOICE_GAP);
			if (!opt.footer.empty()) body += S(14) + measureHeight(hdc, opt.footer.c_str(), textW - S(22), FONT_CAPTION);
			ReleaseDC(NULL, hdc);
			if (opt.icon != MSG_NONE && body < S(MSG_ICON)) body = S(MSG_ICON);
			h += body + S(MSG_PAD) + S(MSG_FOOTER_H);

			RECT rc = { 0, 0, w, h };
			adjustWindowRect(rc, style, exStyle, windowDpi);
			int ww = rc.right - rc.left, wh = rc.bottom - rc.top;
			MONITORINFO mi = { sizeof(mi) };
			GetMonitorInfo(MonitorFromRect(&anchor, MONITOR_DEFAULTTONEAREST), &mi);
			RECT wa = mi.rcWork;
			int x = anchor.left + ((anchor.right - anchor.left) - ww) / 2;
			int y = anchor.top + ((anchor.bottom - anchor.top) - wh) / 2;
			x = max((int)wa.left, min(x, (int)wa.right - ww));
			y = max((int)wa.top, min(y, (int)wa.bottom - wh));
			minW = MSG_W; minH = 100;
			if (!createWindow(x, y, ww, wh)) return false;
			ShowWindow(hDlg, SW_SHOWNORMAL);
			UpdateWindow(hDlg);
			SetForegroundWindow(hDlg);
			return true;
		}
	};

	int showMessage(HWND owner, MessageOptions& options) {
		if (options.buttons.empty()) options.buttons.push_back({ IDOK, L"OK", true });
		if (owner && !IsWindow(owner)) owner = NULL;
		if (owner) owner = GetAncestor(owner, GA_ROOT);
		int oldDpi = dpi();
		MessageDialog dialog(options);
		bool ownerEnabled = owner && IsWindowEnabled(owner);
		if (!dialog.open(owner)) {
			setDpi(oldDpi);
			return options.cancelId;
		}
		if (ownerEnabled) EnableWindow(owner, FALSE);
		MSG msg;
		bool quit = false;
		while (!dialog.done) {
			BOOL r = GetMessage(&msg, NULL, 0, 0);
			if (r == 0) { quit = true; break; }
			if (r < 0) break;
			TranslateMessage(&msg);
			DispatchMessage(&msg);
		}
		if (ownerEnabled) EnableWindow(owner, TRUE);
		dialog.closeDialog();
		if (owner && IsWindowVisible(owner)) SetForegroundWindow(owner);
		if (quit) PostQuitMessage((int)msg.wParam);
		setDpi(oldDpi);
		return dialog.result;
	}

	int messageBox(HWND owner, const wstring& textValue, const wstring& title, const UINT& flags) {
		MessageOptions o;
		o.windowTitle = title.empty() ? L"OpenKey" : title;
		//short first paragraph: use it as the heading
		size_t para = textValue.find(L"\n\n");
		if (para != wstring::npos && para <= 100) {
			o.heading = textValue.substr(0, para);
			o.text = textValue.substr(para + 2);
		} else {
			o.text = textValue;
		}
		switch (flags & MB_ICONMASK) {
		case MB_ICONERROR: o.icon = MSG_ERROR; break;
		case MB_ICONWARNING: o.icon = MSG_WARNING; break;
		case MB_ICONQUESTION: o.icon = MSG_QUESTION; break;
		default: o.icon = MSG_INFO; break;
		}
		switch (flags & MB_TYPEMASK) {
		case MB_OKCANCEL:
			o.buttons = { { IDOK, L"OK", true }, { IDCANCEL, L"Hủy", false } };
			o.cancelId = IDCANCEL;
			break;
		case MB_YESNO:
			o.buttons = { { IDYES, L"Có", true }, { IDNO, L"Không", false } };
			o.cancelId = IDNO;
			break;
		case MB_YESNOCANCEL:
			o.buttons = { { IDYES, L"Có", true }, { IDNO, L"Không", false }, { IDCANCEL, L"Hủy", false } };
			o.cancelId = IDCANCEL;
			break;
		default:
			o.buttons = { { IDOK, L"OK", true } };
			o.cancelId = IDOK;
			break;
		}
		return showMessage(owner, o);
	}
}
