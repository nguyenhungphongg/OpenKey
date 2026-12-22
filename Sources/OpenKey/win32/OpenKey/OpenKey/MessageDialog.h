/*----------------------------------------------------------
OpenKey - The Cross platform Open source Vietnamese Keyboard application.

This file is belong to the OpenKey project, Win32 version
which is released under GPL license.

Message dialog with the app style (instead of MessageBox / TaskDialog).
-----------------------------------------------------------*/
#pragma once
#include "ModernWindow.h"

namespace ui {
	enum MessageIcon {
		MSG_NONE = 0,
		MSG_INFO,
		MSG_WARNING,
		MSG_ERROR,
		MSG_QUESTION,
		MSG_SUCCESS,
	};

	struct MessageButton {
		int id;
		wstring text;
		bool primary;
	};

	struct MessageChoice {
		wstring title;
		wstring desc;
		bool enabled = true;
	};

	struct MessageOptions {
		wstring windowTitle = L"OpenKey";
		wstring heading;					//big text, may be empty
		wstring text;						//content
		wstring footer;						//small text above the buttons
		MessageIcon icon = MSG_INFO;
		vector<MessageButton> buttons;		//right to left order is reversed: first button is the leftmost
		int cancelId = IDCANCEL;			//result of Esc / close button
		vector<MessageChoice> choices;		//optional radio list
		int choice = 0;						//in: default choice, out: chosen one
	};

	//modal (the owner is disabled until the dialog is closed), return the id of the pressed button
	int showMessage(HWND owner, MessageOptions& options);

	//drop-in for MessageBox: MB_OK, MB_OKCANCEL, MB_YESNO, MB_YESNOCANCEL and MB_ICON*
	//return IDOK, IDCANCEL, IDYES or IDNO
	int messageBox(HWND owner, const wstring& text, const wstring& title, const UINT& flags);
}
