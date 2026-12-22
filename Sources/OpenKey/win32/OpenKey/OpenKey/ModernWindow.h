/*----------------------------------------------------------
OpenKey - The Cross platform Open source Vietnamese Keyboard application.

This file is belong to the OpenKey project, Win32 version
which is released under GPL license.

Modern UI: a custom drawn window with "setting cards" (Windows 11 style).
-----------------------------------------------------------*/
#pragma once
#include "BaseDialog.h"
#include "UITheme.h"
#include <functional>
#include <memory>

namespace ui {
	enum ItemType {
		ITEM_SECTION = 0,	//section header text
		ITEM_TOGGLE,		//card: title/desc + toggle switch
		ITEM_DROPDOWN,		//card: title/desc + dropdown
		ITEM_SEGMENT,		//card: title/desc + segmented buttons
		ITEM_BUTTON,		//card: title/desc + button
		ITEM_LINK,			//card: whole card clickable, open link icon
		ITEM_HOTKEY,		//card: title/desc + modifier chips + key box (+ beep)
		ITEM_KEY,			//card: title/desc + one key box on the right (a typing key: letter, digit, symbol)
		ITEM_TEXT,			//card: multi-line paragraph
		ITEM_ABOUT,			//about header: app icon, name, version, author
		ITEM_FREE_BUTTON,	//button with absolute position (not in list)
		ITEM_FREE_TOGGLE,	//toggle + label with absolute position (not in list)
		ITEM_FREE_TILE,		//tile: big icon on top, label below, absolute position
	};

	//hot parts in an item
	enum HitPart {
		PART_NONE = 0,
		PART_ROW,
		PART_CONTROL,
		PART_SEGMENT0 = 100,	//PART_SEGMENT0 + index
		PART_CHIP_CTRL = 200,
		PART_CHIP_ALT,
		PART_CHIP_WIN,
		PART_CHIP_SHIFT,
		PART_CHIP_BEEP,
		PART_KEYBOX,
		PART_DELETE,
		PART_HOTKEY_TOGGLE,		//hotkey: turn on/off
		PART_HOTKEY_CLEAR,		//hotkey: clear the keys ("Không có")
		PART_HELP,				//"?" help icon of an item
	};

	struct Item {
		ItemType type = ITEM_SECTION;
		wstring title, desc, icon;
		wstring help;				//long explanation: "?" icon after the title, shown when hovered
		RECT helpRc = { 0 };		//"?" icon (content coordinates, set when painted)
		wstring buttonText, buttonIcon;
		bool primary = false;
		int controlWidth = 0;		//dropdown width override (96 dpi), 0: default
		bool showState = true;		//toggle: show "Đang bật/Đang tắt" text
		vector<wstring> options;

		std::function<int()> get;				//toggle: 0/1, dropdown/segment: index
		std::function<void(int)> set;
		std::function<void()> onClick;			//button, link
		std::function<bool()> enabled;
		std::function<bool()> visible;			//nullptr: always shown

		//hotkey
		int* hotkey = NULL;
		bool hotkeyBeep = false;
		bool anyKey = false;					//hotkey accepts any key (CapsLock, Space, F1...) and records held modifiers
		bool modifiersOnly = false;				//hotkey: only the modifier chips (no key box)
		std::function<void()> onDelete;			//hotkey: show delete button
		bool hotkeySwitchable = false;			//hotkey: on/off toggle (HOTKEY_DISABLED bit) & "Xoá phím" button
		std::function<void()> onHotkeyChanged;	//save the hotkey value

		//layout result (content coordinates)
		RECT rc = { 0 };
		RECT ctrl = { 0 };
		RECT parts[10] = { 0 };	//segments / chips, hotkey: 8 on/off toggle, 9 clear button

		bool isEnabled() const { return !enabled || enabled(); }
	};
	typedef std::shared_ptr<Item> ItemPtr;

	//helpers to build items
	ItemPtr section(const wstring& title);
	ItemPtr toggle(const wstring& icon, const wstring& title, const wstring& desc,
				   std::function<int()> get, std::function<void(int)> set, std::function<bool()> enabled = nullptr);
	ItemPtr dropdown(const wstring& icon, const wstring& title, const wstring& desc, const vector<wstring>& options,
					 std::function<int()> get, std::function<void(int)> set);
	ItemPtr segment(const wstring& icon, const wstring& title, const wstring& desc, const vector<wstring>& options,
					std::function<int()> get, std::function<void(int)> set);
	ItemPtr button(const wstring& icon, const wstring& title, const wstring& desc, const wstring& buttonText,
				   std::function<void()> onClick, const bool& primary = false);
	ItemPtr link(const wstring& icon, const wstring& title, const wstring& desc, std::function<void()> onClick);
	ItemPtr hotkey(const wstring& icon, const wstring& title, const wstring& desc, int* value, const bool& hasBeep,
				   std::function<void()> onChanged);
	ItemPtr paragraph(const wstring& textValue);
	//value: key code | 0x800 (Shift, not for letters), 0: none
	ItemPtr keyBox(const wstring& icon, const wstring& title, const wstring& desc, int* value, std::function<void()> onChanged);
	ItemPtr about();
	ItemPtr freeButton(const wstring& text, const wstring& icon, const bool& primary, std::function<void()> onClick);
	ItemPtr freeTile(const wstring& icon, const wstring& text, std::function<void()> onClick, const bool& danger = false);
	ItemPtr freeToggle(const wstring& text, std::function<int()> get, std::function<void(int)> set);

	//small popup with a text (app style tooltip) under/above anchor (screen coordinates)
	void showHelpTip(HWND owner, const RECT& anchor, const wstring& text);
	void hideHelpTip();

	void openUrl(LPCWSTR url);
	wstring keyName(const unsigned short& code);

	/**
	 * Base class of all modern windows.
	 * - list items: laid out vertically inside listRect, scrollable
	 * - free items: positioned by subclass in layout()
	 */
	class ModernWindow : public BaseDialog {
	protected:
		vector<ItemPtr> items;		//list items
		vector<ItemPtr> freeItems;	//absolute items
		RECT listRect = { 0 };		//client area of list
		int listPadding = 0;		//horizontal padding inside listRect
		int scrollPos = 0, contentHeight = 0;
		int clientW = 0, clientH = 0;

		Item* hoverItem = NULL;
		int hoverPart = PART_NONE;
		Item* pressedItem = NULL;
		int pressedPart = PART_NONE;
		Item* focusHotkey = NULL;	//hotkey item waiting for a key
		bool trackingMouse = false;
		bool draggingThumb = false;
		bool swallowAltUp = false;
		int dragStartY = 0, dragStartScroll = 0;

		wstring className;
		DWORD style, exStyle;
		int initialW, initialH, minW, minH;
		wstring windowTitle;
		bool popup = false;			//borderless popup with drop shadow
		HWND ownerWnd = NULL;		//owner window (modal dialogs)
		int windowDpi = 0;			//DPI of the monitor this window is on (0: not known yet)

	protected:
		virtual void onCreate() {}
		virtual void layout();				//compute listRect & free items; default: list fills client
		virtual void paintBackground(HDC hdc, Gdiplus::Graphics& g);	//before list
		virtual void paintOverlay(HDC hdc, Gdiplus::Graphics& g) {}	//after list
		virtual LRESULT handleMessage(UINT msg, WPARAM wParam, LPARAM lParam, bool& handled) { return 0; }
		virtual bool onClickBackground(const POINT& pt) { return false; }	//click not on any item
		virtual void onMouseMoveBackground(const POINT& pt) {}
		virtual void onClose();

		void layoutList(HDC hdc);
		void paintList(HDC hdc, Gdiplus::Graphics& g);
		void paintItem(HDC hdc, Gdiplus::Graphics& g, Item* item, const int& dy);
		void hitTest(const POINT& pt, Item*& item, int& part);
		void activate(Item* item, const int& part);
		void showDropdown(Item* item);
		void showItemHelp(Item* it);
		void setItems(const vector<ItemPtr>& list);
		void scrollTo(int pos);
		void relayout();
		RECT thumbRect();
		bool createWindow(int x, int y, int w, int h);

		INT_PTR eventProc(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam) override { return 0; }
		LRESULT wndProc(UINT msg, WPARAM wParam, LPARAM lParam);
		static LRESULT CALLBACK StaticWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

	public:
		ModernWindow(const HINSTANCE& hInstance, const wstring& title, const int& w, const int& h, const bool& resizable);
		virtual ~ModernWindow();
		void show() override;
		void closeDialog() override;
		void fillData() override;	//repaint with current settings
	};
}
