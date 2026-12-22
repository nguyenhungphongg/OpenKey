/*----------------------------------------------------------
OpenKey - The Cross platform Open source Vietnamese Keyboard application.

This file is belong to the OpenKey project, Win32 version
which is released under GPL license.

Edit the word at the cursor ("Sửa chữ tại con trỏ"): after the user moves the cursor (arrow keys,
Home/End, mouse click), read the word right before the cursor, so the next key can change it
("văn" + "4" -> "vẵn") instead of starting a new word ("văn4").
The text is read from the application on a worker thread (the keyboard hook must never wait long
for another application):
  - Scintilla (Notepad++...): Scintilla messages
  - standard Edit controls: WM_GETTEXT
  - others: UI Automation (Notepad, Word, WordPad, browsers...)
Terminals and applications that don't give their text (Zalo, Electron apps...) return
CARET_WORD_UNKNOWN: the keyboard hook then uses the text typed since the last click (TypedText).
-----------------------------------------------------------*/
#pragma once
#include "stdafx.h"

extern int vEditAtCursor;

enum CaretWordStatus {
	CARET_WORD_UNKNOWN = 0,	//the application doesn't give its text (or it didn't answer in time)
	CARET_WORD_NONE,		//text read: no word right before the cursor, cursor inside a word, or text selected
	CARET_WORD_FOUND		//word found
};

//start the worker thread
void caretWordInit();

//the cursor was moved: read the word before the cursor soon
void caretWordRequest();

//text or focus changed: forget the request
void caretWordCancel();

//true if the cursor was moved and no key was typed since
bool caretWordPending();

//get the word right before the cursor, waiting at most waitMs for the worker thread
CaretWordStatus caretWordGet(wstring& word, const DWORD& waitMs);

//true if the last read was in a terminal (the text typed there is more reliable than what the terminal gives)
bool caretWordIsTerminal();

//diagnostic log (%TEMP%\OpenKey-caret.log)
void caretLog(const wchar_t* format, ...);

/*---------------- text typed in the current field ----------------*/
//Used when the application doesn't give its text: OpenKey knows what it typed and where the arrow keys moved the cursor.
void typedTextReset(const bool& knownEmpty, const wchar_t* reason = L"");	//knownEmpty: new line / empty field (Enter); false: unknown text (click, focus change...)
void typedTextInsert(const wchar_t& c);
void typedTextBackspace(const int& count);
void typedTextDelete();							//Delete key
bool typedTextMoveCaret(const int& delta);		//false (and reset) if the cursor leaves the known text
bool typedTextWordBeforeCaret(wstring& word);
void typedTextLogState(const wchar_t* where);
bool typedTextKnown();							//true if OpenKey knows the text before the cursor
