/*----------------------------------------------------------
OpenKey - The Cross platform Open source Vietnamese Keyboard application.

This file is belong to the OpenKey project, Win32 version
which is released under GPL license.

Edit the word at the cursor: read the word before the cursor (worker thread).
-----------------------------------------------------------*/
//UI Automation first: engine headers (using namespace std, byte...) conflict with it
#include <windows.h>
#include <UIAutomation.h>
#include "CaretWord.h"
#include "AppRules.h"

int vEditAtCursor = 1;

/*---------------- diagnostic log: %TEMP%\OpenKey-caret.log ----------------*/
#define CARET_DEBUG_LOG 0	//1 only to debug: the log contains the typed text
static CRITICAL_SECTION _logLock;
static bool _logReady = false;
void caretLog(const wchar_t* format, ...) {
#if CARET_DEBUG_LOG
	if (!_logReady) return;
	wchar_t line[600];
	SYSTEMTIME t;
	GetLocalTime(&t);
	int n = swprintf_s(line, L"%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
	va_list args;
	va_start(args, format);
	vswprintf_s(line + n, 600 - n, format, args);
	va_end(args);
	wcscat_s(line, L"\r\n");
	char utf8[1800];
	int len = WideCharToMultiByte(CP_UTF8, 0, line, -1, utf8, sizeof(utf8), NULL, NULL);
	if (len <= 1) return;
	wchar_t path[MAX_PATH];
	GetTempPathW(MAX_PATH, path);
	wcscat_s(path, L"OpenKey-caret.log");
	EnterCriticalSection(&_logLock);
	HANDLE f = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if (f != INVALID_HANDLE_VALUE) {
		DWORD written;
		WriteFile(f, utf8, len - 1, &written, NULL);
		CloseHandle(f);
	}
	LeaveCriticalSection(&_logLock);
#endif
}

#define MAX_WORD_LENGTH 10	//longest Vietnamese word is 7 letters ("nghiêng"), longer words are not loaded
#define READ_BACK_CHARS 16
#define MESSAGE_TIMEOUT 150

static HANDLE _requestEvent = NULL;		//worker: a request is waiting
static HANDLE _doneEvent = NULL;		//hook: a result is ready
static CRITICAL_SECTION _lock;
static LONG _seq = 0;					//increased by every request
static volatile LONG _pendingSeq = -1;	//request the hook waits for, -1: none
static LONG _resultSeq = -1;			//request the result belongs to
static CaretWordStatus _resultStatus = CARET_WORD_UNKNOWN;
static wstring _resultWord;

static inline bool isWordChar(const wchar_t& c) {
	return IsCharAlphaW(c) != 0;
}

/**
 * textBefore: text that ends at the cursor, nextChar: character right after the cursor (0: none)
 */
static CaretWordStatus wordFromText(const wstring& textBefore, const wchar_t& nextChar, wstring& word) {
	word.clear();
	if (nextChar != 0 && isWordChar(nextChar))
		return CARET_WORD_NONE; //"vă|n": inside a word
	size_t start = textBefore.size();
	while (start > 0 && isWordChar(textBefore[start - 1]))
		start--;
	size_t count = textBefore.size() - start;
	if (count == 0 || count > MAX_WORD_LENGTH)
		return CARET_WORD_NONE;
	word = textBefore.substr(start);
	return CARET_WORD_FOUND;
}

template <class T> static inline void safeRelease(T*& p) {
	if (p) {
		p->Release();
		p = NULL;
	}
}

static bool sendTimeout(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam, LRESULT& result) {
	DWORD_PTR r = 0;
	if (!SendMessageTimeoutW(hWnd, msg, wParam, lParam, SMTO_ABORTIFHUNG | SMTO_BLOCK, MESSAGE_TIMEOUT, &r))
		return false;
	result = (LRESULT)r;
	return true;
}

/*---------------- Scintilla (Notepad++, Notepad2, SciTE...) ----------------*/
#define SCI_GETLENGTH 2006
#define SCI_GETCHARAT 2007
#define SCI_GETCURRENTPOS 2008
#define SCI_GETANCHOR 2009
#define SCI_GETCODEPAGE 2137
#define SCI_GETSELECTIONS 2570

static CaretWordStatus readScintilla(HWND hWnd, wstring& word) {
	LRESULT pos, anchor, length, codePage, selections;
	if (!sendTimeout(hWnd, SCI_GETCURRENTPOS, 0, 0, pos) || !sendTimeout(hWnd, SCI_GETANCHOR, 0, 0, anchor) ||
		!sendTimeout(hWnd, SCI_GETLENGTH, 0, 0, length) || !sendTimeout(hWnd, SCI_GETCODEPAGE, 0, 0, codePage))
		return CARET_WORD_UNKNOWN;
	if (pos != anchor || (sendTimeout(hWnd, SCI_GETSELECTIONS, 0, 0, selections) && selections > 1))
		return CARET_WORD_NONE;
	//bytes before and after the cursor (one character is up to 4 bytes in UTF-8)
	string before, after;
	LRESULT from = pos - READ_BACK_CHARS * 3;
	if (from < 0) from = 0;
	for (LRESULT p = from; p < pos + 4 && p < length; p++) {
		LRESULT c;
		if (!sendTimeout(hWnd, SCI_GETCHARAT, (WPARAM)p, 0, c))
			return CARET_WORD_UNKNOWN;
		(p < pos ? before : after).push_back((char)(c & 0xFF));
	}
	UINT cp = (codePage == 65001) ? CP_UTF8 : CP_ACP;
	auto decode = [cp](const string& s) {
		wstring w;
		if (s.empty()) return w;
		int n = MultiByteToWideChar(cp, 0, s.data(), (int)s.size(), NULL, 0);
		if (n > 0) {
			w.resize(n);
			MultiByteToWideChar(cp, 0, s.data(), (int)s.size(), &w[0], n);
		}
		return w;
	};
	wstring textAfter = decode(after);
	return wordFromText(decode(before), textAfter.empty() ? 0 : textAfter[0], word);
}

/*---------------- standard Edit control ----------------*/
static CaretWordStatus readEdit(HWND hWnd, wstring& word) {
	LRESULT sel, length;
	if (!sendTimeout(hWnd, EM_GETSEL, 0, 0, sel) || !sendTimeout(hWnd, WM_GETTEXTLENGTH, 0, 0, length))
		return CARET_WORD_UNKNOWN;
	DWORD start = LOWORD(sel), end = HIWORD(sel);
	if (start != end)
		return CARET_WORD_NONE;
	if (length <= 0)
		return CARET_WORD_NONE;
	if (length > 60000 || (GetWindowLongW(hWnd, GWL_STYLE) & ES_PASSWORD))
		return CARET_WORD_UNKNOWN;
	wstring text((size_t)length + 1, 0);
	LRESULT copied;
	if (!sendTimeout(hWnd, WM_GETTEXT, (WPARAM)(length + 1), (LPARAM)&text[0], copied))
		return CARET_WORD_UNKNOWN;
	text.resize((size_t)copied);
	if (end > text.size())
		return CARET_WORD_UNKNOWN;
	size_t from = end > READ_BACK_CHARS ? end - READ_BACK_CHARS : 0;
	return wordFromText(text.substr(from, end - from), end < text.size() ? text[end] : 0, word);
}

/*---------------- UI Automation ----------------*/
static wstring rangeText(IUIAutomationTextRange* range) {
	wstring text;
	BSTR bstr = NULL;
	if (SUCCEEDED(range->GetText(READ_BACK_CHARS + 4, &bstr)) && bstr) {
		text.assign(bstr, SysStringLen(bstr));
		SysFreeString(bstr);
	}
	return text;
}

static bool hasTextPattern(IUIAutomationElement* e) {
	VARIANT v;
	VariantInit(&v);
	bool result = SUCCEEDED(e->GetCurrentPropertyValue(UIA_IsTextPatternAvailablePropertyId, &v)) && v.vt == VT_BOOL && v.boolVal;
	VariantClear(&v);
	return result;
}

//element that has the Text pattern: the focused element, a focused descendant, or a parent (AddRef-ed, NULL if none)
static IUIAutomationElement* findTextElement(IUIAutomation* uia, IUIAutomationElement* focused) {
	if (hasTextPattern(focused)) {
		focused->AddRef();
		return focused;
	}
	IUIAutomationElement* found = NULL;
	IUIAutomationCondition* textCondition = NULL;
	IUIAutomationCondition* focusCondition = NULL;
	IUIAutomationCondition* both = NULL;
	VARIANT v;
	v.vt = VT_BOOL;
	v.boolVal = VARIANT_TRUE;
	if (SUCCEEDED(uia->CreatePropertyCondition(UIA_IsTextPatternAvailablePropertyId, v, &textCondition)) &&
		SUCCEEDED(uia->CreatePropertyCondition(UIA_HasKeyboardFocusPropertyId, v, &focusCondition)) &&
		SUCCEEDED(uia->CreateAndCondition(textCondition, focusCondition, &both))) {
		focused->FindFirst(TreeScope_Descendants, both, &found);
	}
	safeRelease(both);
	safeRelease(focusCondition);
	safeRelease(textCondition);
	if (found)
		return found;
	//a parent with text (Zalo: the message box is a group inside a document): readUIAutomation checks the caret is in the focused element
	IUIAutomationTreeWalker* walker = NULL;
	if (SUCCEEDED(uia->get_ControlViewWalker(&walker)) && walker) {
		IUIAutomationElement* current = focused;
		current->AddRef();
		for (int level = 0; level < 4 && current; level++) {
			IUIAutomationElement* parent = NULL;
			walker->GetParentElement(current, &parent);
			current->Release();
			current = parent;
			if (current && hasTextPattern(current)) {
				found = current;
				break;
			}
		}
		if (current && current != found) current->Release();
		walker->Release();
	}
	return found;
}

//set by readUIAutomation when the application gives its text but not its caret
static bool noCaretInfo = false;

static CaretWordStatus readUIAutomation(IUIAutomation* uia, wstring& word) {
	CaretWordStatus status = CARET_WORD_UNKNOWN;
	IUIAutomationElement* element = NULL;
	IUIAutomationTextPattern* textPattern = NULL;
	IUIAutomationTextPattern2* textPattern2 = NULL;
	IUIAutomationTextRangeArray* selection = NULL;
	IUIAutomationTextRange* caret = NULL;
	IUIAutomationTextRange* before = NULL;
	IUIAutomationTextRange* after = NULL;
	IUIAutomationTextRange* document = NULL;
	IUIAutomationElement* focused = NULL;	//focused element when the text comes from another element (parent / child)
	int pid = 0, length = 0, moved = 0, compare = 0;
	wstring textAfter;

	if (uia == NULL || FAILED(uia->GetFocusedElement(&element)) || element == NULL)
		goto done;
	if (FAILED(element->get_CurrentProcessId(&pid)) || pid == (int)GetCurrentProcessId())
		goto done;
	{
		CONTROLTYPEID controlType = 0;
		element->get_CurrentControlType(&controlType);
		//the focused element may be a container (Chromium, Electron apps like Zalo): use the focused text field inside it,
		//or the nearest parent that has text
		IUIAutomationElement* textElement = findTextElement(uia, element);
		caretLog(L"  uia: focused controlType=%d textElement=%s", controlType, textElement == NULL ? L"none" : (textElement == element ? L"self" : L"other"));
		if (textElement == NULL)
			goto done;
		if (textElement != element) {
			focused = element;
			element = textElement;
		} else {
			textElement->Release();
		}
	}
	element->GetCurrentPatternAs(UIA_TextPattern2Id, __uuidof(IUIAutomationTextPattern2), (void**)&textPattern2);
	if (textPattern2) {
		textPattern = textPattern2;
		textPattern->AddRef();
	} else {
		element->GetCurrentPatternAs(UIA_TextPatternId, __uuidof(IUIAutomationTextPattern), (void**)&textPattern);
	}
	if (textPattern == NULL)
		goto done;

	//typing replaces selected text: nothing to edit then
	if (SUCCEEDED(textPattern->GetSelection(&selection)) && selection) {
		selection->get_Length(&length);
		if (length > 1) {
			status = CARET_WORD_NONE;
			goto done;
		}
		if (length == 1 && SUCCEEDED(selection->GetElement(0, &caret)) && caret) {
			if (FAILED(caret->CompareEndpoints(TextPatternRangeEndpoint_Start, caret, TextPatternRangeEndpoint_End, &compare)) || compare != 0) {
				status = CARET_WORD_NONE;
				goto done;
			}
		}
	}
	if (caret == NULL && textPattern2) {
		BOOL isActive = FALSE;
		textPattern2->GetCaretRange(&isActive, &caret);
	}
	if (caret == NULL)
		goto done;

	//Chromium text ranges go out of the text field (message list, buttons...): keep them inside the field
	if (focused) {
		//text of a parent document: limit to the focused element, the caret must be inside it
		//(Zalo's message box doesn't give its caret: the parent's caret is somewhere else -> unknown)
		int startCompare = 0, endCompare = 0;
		if (FAILED(textPattern->RangeFromChild(focused, &document)) || document == NULL ||
			FAILED(caret->CompareEndpoints(TextPatternRangeEndpoint_Start, document, TextPatternRangeEndpoint_Start, &startCompare)) ||
			FAILED(caret->CompareEndpoints(TextPatternRangeEndpoint_Start, document, TextPatternRangeEndpoint_End, &endCompare)) ||
			startCompare < 0 || endCompare > 0) {
			caretLog(L"  uia: caret is not in the focused element");
			status = CARET_WORD_UNKNOWN;
			noCaretInfo = true;
			goto done;
		}
	} else if (FAILED(textPattern->get_DocumentRange(&document)) || document == NULL) {
		goto done;
	}
	if (FAILED(caret->Clone(&after)) || after == NULL ||
		FAILED(after->MoveEndpointByUnit(TextPatternRangeEndpoint_End, TextUnit_Character, 1, &moved)))
		goto done;
	if (SUCCEEDED(after->CompareEndpoints(TextPatternRangeEndpoint_End, document, TextPatternRangeEndpoint_End, &compare)) && compare > 0)
		after->MoveEndpointByRange(TextPatternRangeEndpoint_End, document, TextPatternRangeEndpoint_End);
	textAfter = rangeText(after);
	if (FAILED(caret->Clone(&before)) || before == NULL ||
		FAILED(before->MoveEndpointByUnit(TextPatternRangeEndpoint_Start, TextUnit_Character, -READ_BACK_CHARS, &moved)))
		goto done;
	if (SUCCEEDED(before->CompareEndpoints(TextPatternRangeEndpoint_Start, document, TextPatternRangeEndpoint_Start, &compare)) && compare < 0)
		before->MoveEndpointByRange(TextPatternRangeEndpoint_Start, document, TextPatternRangeEndpoint_Start);
	status = wordFromText(rangeText(before), textAfter.empty() ? 0 : textAfter[0], word);

done:
	safeRelease(focused);
	safeRelease(document);
	safeRelease(after);
	safeRelease(before);
	safeRelease(caret);
	safeRelease(selection);
	safeRelease(textPattern2);
	safeRelease(textPattern);
	safeRelease(element);
	return status;
}

//terminals draw their own text box: the console cursor is not where the user types (Claude Code, vim...)
static bool isTerminal(HWND hWnd) {
	static const wchar_t* terminals[] = {
		L"windowsterminal.exe", L"openconsole.exe", L"conhost.exe", L"cmd.exe", L"powershell.exe", L"pwsh.exe",
		L"wsl.exe", L"bash.exe", L"mintty.exe", L"alacritty.exe", L"wezterm-gui.exe", L"hyper.exe", L"tabby.exe",
		L"putty.exe", L"kitty.exe", L"mobaxterm.exe", L"termius.exe", L"warp.exe"
	};
	wchar_t cls[64] = { 0 };
	GetClassNameW(hWnd, cls, 64);
	if (!wcscmp(cls, L"ConsoleWindowClass") || !wcscmp(cls, L"CASCADIA_HOSTING_WINDOW_CLASS") || !wcscmp(cls, L"PseudoConsoleWindow"))
		return true;
	wstring exe = appRuleExeOfWindow(hWnd);
	for (const wchar_t* t : terminals)
		if (exe == t) return true;
	return false;
}

static volatile LONG _resultIsTerminal = 0;

/*---------------- applications OpenKey doesn't ask for their text ----------------*/
//Asking an application for its UI Automation tree makes it work on its own UI thread. Games answer slowly
//(TFT, Unreal Engine: 150 ms for every click, up to 4 s) and stall meanwhile, and the keyboard hook waited
//for the answer before letting the next key go: keys pressed right after a click came late or were missed.
#define SKIP_PROCESS_MAX 16
#define SLOW_READ_MS 100		//a read this slow that finds no text field...
#define SLOW_READ_TIMES 5		//...this many times in a row: don't ask this application again
static volatile DWORD _skipProcesses[SKIP_PROCESS_MAX] = { 0 };	//read by the keyboard hook thread too
static volatile LONG _skipCount = 0;

static bool isSkippedProcess(const DWORD& pid) {
	for (int i = 0; i < SKIP_PROCESS_MAX; i++)
		if (_skipProcesses[i] == pid) return true;
	return false;
}

static void skipProcess(const DWORD& pid, const wchar_t* reason) {
	if (pid == 0 || isSkippedProcess(pid)) return;
	LONG index = InterlockedIncrement(&_skipCount) - 1;
	_skipProcesses[index % SKIP_PROCESS_MAX] = pid;
	caretLog(L"  uia: process %lu: %s, use typed text from now", pid, reason);
}

//windows of game engines: no text field to edit, and UI Automation requests make the game stall
static bool isGameEngineWindow(HWND hWnd) {
	static const wchar_t* classes[] = {
		L"UnrealWindow", L"LaunchUnrealUWindowsClient", L"UnityWndClass", L"RiotWindowClass", L"SDL_app",
		L"GLFW30", L"Valve001", L"CryENGINE", L"OgreD3D11Wnd", L"OgreGLWindow", L"Direct3DWindowClass",
	};
	wchar_t cls[64] = { 0 };
	if (hWnd == NULL || GetClassNameW(hWnd, cls, 64) == 0)
		return false;
	for (const wchar_t* c : classes)
		if (!wcscmp(cls, c)) return true;
	return false;
}

static CaretWordStatus readWordBeforeCaret(IUIAutomation* uia, wstring& word) {
	word.clear();
	HWND fg = GetForegroundWindow();
	if (fg == NULL)
		return CARET_WORD_UNKNOWN;
	DWORD pid = 0;
	DWORD thread = GetWindowThreadProcessId(fg, &pid);
	if (pid == GetCurrentProcessId())
		return CARET_WORD_NONE;
	if (isSkippedProcess(pid) || isGameEngineWindow(fg))
		return CARET_WORD_UNKNOWN;
	GUITHREADINFO info = { sizeof(GUITHREADINFO) };
	HWND focus = (GetGUIThreadInfo(thread, &info) && info.hwndFocus) ? info.hwndFocus : fg;
	wchar_t cls[64] = { 0 };
	GetClassNameW(focus, cls, 64);
	if (!wcsncmp(cls, L"Scintilla", 9))
		return readScintilla(focus, word);
	if (!_wcsicmp(cls, L"Edit"))
		return readEdit(focus, word);
	//applications that don't give their caret (Zalo): don't ask again (each request makes them work, typing lags)
	//(3 times in a row: the focus may be on a button for a moment in other applications)
	static DWORD failedProcess = 0;
	static int failedTimes = 0;
	//applications that answer slowly and have no text field (games): don't ask again
	//(measured: games 97% of the reads >= 100 ms, text applications 0.3% - 11%: 5 in a row never happens there)
	static DWORD slowProcess = 0;
	static int slowTimes = 0;
	noCaretInfo = false;
	DWORD start = GetTickCount();
	CaretWordStatus status = readUIAutomation(uia, word);
	bool slowNothing = status == CARET_WORD_UNKNOWN && GetTickCount() - start >= SLOW_READ_MS;
	if (noCaretInfo) {
		failedTimes = (failedProcess == pid) ? failedTimes + 1 : 1;
		failedProcess = pid;
		if (failedTimes >= 3)
			skipProcess(pid, L"doesn't give its caret");
	} else if (status != CARET_WORD_UNKNOWN && failedProcess == pid) {
		failedTimes = 0;
	}
	if (slowNothing) {
		slowTimes = (slowProcess == pid) ? slowTimes + 1 : 1;
		slowProcess = pid;
		if (slowTimes >= SLOW_READ_TIMES)
			skipProcess(pid, L"answers slowly without a text field");
	} else if (slowProcess == pid) {
		slowTimes = 0;
	}
	return status;
}

static DWORD WINAPI workerThread(LPVOID) {
	CoInitializeEx(NULL, COINIT_MULTITHREADED);
	IUIAutomation* uia = NULL;
	CoCreateInstance(__uuidof(CUIAutomation), NULL, CLSCTX_INPROC_SERVER, __uuidof(IUIAutomation), (void**)&uia);
	if (uia) {
		//never wait long for an application that doesn't answer
		IUIAutomation2* uia2 = NULL;
		if (SUCCEEDED(uia->QueryInterface(__uuidof(IUIAutomation2), (void**)&uia2)) && uia2) {
			uia2->put_ConnectionTimeout(1000);
			uia2->put_TransactionTimeout(500);
			uia2->Release();
		}
	}
	while (true) {
		WaitForSingleObject(_requestEvent, INFINITE);
		//let the application move its cursor first; several arrow keys in a row: read once
		LONG seq;
		do {
			seq = _pendingSeq;
			Sleep(25);
		} while (seq != _pendingSeq);
		if (seq < 0)
			continue;
		wstring word;
		DWORD startTime = GetTickCount();
		HWND fg = GetForegroundWindow();
		wchar_t cls[64] = { 0 };
		DWORD pid = 0;
		GUITHREADINFO info = { sizeof(GUITHREADINFO) };
		if (GetGUIThreadInfo(GetWindowThreadProcessId(fg, &pid), &info) && info.hwndFocus)
			GetClassNameW(info.hwndFocus, cls, 64);
		bool terminal = isTerminal(fg);
		CaretWordStatus status = readWordBeforeCaret(uia, word);
		caretLog(L"read #%ld: app=%s focusClass=%s terminal=%d -> status=%d word=\"%s\" (%lu ms)", seq,
			appRuleExeOfWindow(fg).c_str(), cls, terminal, (int)status, word.c_str(), GetTickCount() - startTime);
		EnterCriticalSection(&_lock);
		_resultIsTerminal = terminal;
		if (_pendingSeq == seq) {
			_resultSeq = seq;
			_resultStatus = status;
			_resultWord = word;
		}
		LeaveCriticalSection(&_lock);
		SetEvent(_doneEvent);
	}
	return 0;
}

bool caretWordIsTerminal() {
	return _resultIsTerminal != 0;
}

void caretWordInit() {
	if (_requestEvent != NULL)
		return;
	InitializeCriticalSection(&_lock);
	InitializeCriticalSection(&_logLock);
	_logReady = true;
	_requestEvent = CreateEvent(NULL, FALSE, FALSE, NULL);
	_doneEvent = CreateEvent(NULL, FALSE, FALSE, NULL);
	HANDLE thread = CreateThread(NULL, 0, workerThread, NULL, 0, NULL);
	if (thread)
		CloseHandle(thread);
}

void caretWordRequest() {
	if (!vEditAtCursor || vCodeTable != 0 || _requestEvent == NULL) {
		caretLog(L"request skipped: editAtCursor=%d codeTable=%d", vEditAtCursor, vCodeTable);
		return;
	}
	//(keyboard / mouse hook thread: only cheap checks here) games and applications not asked any more:
	//nothing to read, and the hook must not wait for them at the next key
	HWND fg = GetForegroundWindow();
	DWORD pid = 0;
	GetWindowThreadProcessId(fg, &pid);
	if (isSkippedProcess(pid) || isGameEngineWindow(fg)) {
		caretWordCancel();
		return;
	}
	EnterCriticalSection(&_lock);
	_pendingSeq = ++_seq;
	_resultSeq = -1;
	LeaveCriticalSection(&_lock);
	SetEvent(_requestEvent);
}

void caretWordCancel() {
	_pendingSeq = -1;
}

bool caretWordPending() {
	return _pendingSeq >= 0;
}

CaretWordStatus caretWordGet(wstring& word, const DWORD& waitMs) {
	word.clear();
	LONG seq = _pendingSeq;
	if (seq < 0 || _requestEvent == NULL)
		return CARET_WORD_UNKNOWN;
	DWORD start = GetTickCount();
	while (true) {
		EnterCriticalSection(&_lock);
		bool ready = (_resultSeq == seq);
		CaretWordStatus status = _resultStatus;
		if (ready)
			word = _resultWord;
		LeaveCriticalSection(&_lock);
		if (ready)
			return status;
		DWORD elapsed = GetTickCount() - start;
		if (elapsed >= waitMs || _pendingSeq != seq)
			return CARET_WORD_UNKNOWN;
		WaitForSingleObject(_doneEvent, waitMs - elapsed);
	}
}

/*---------------- text typed in the current field (keyboard hook thread only) ----------------*/
#define TYPED_TEXT_MAX 256
static wstring _typed;
static int _typedCaret = 0;
static bool _typedValid = false;	//false: OpenKey doesn't know the text around the cursor

void typedTextReset(const bool& knownEmpty, const wchar_t* reason) {
	if (_typedValid || knownEmpty)
		caretLog(L"  typed reset: %s (knownEmpty=%d, length was %d)", reason, knownEmpty, (int)_typed.size());
	_typed.clear();
	_typedCaret = 0;
	_typedValid = knownEmpty;
}

void typedTextInsert(const wchar_t& c) {
	if (!_typedValid) { //typing starts after a click / focus change: text before is unknown, keep from here
		_typed.clear();
		_typedCaret = 0;
		_typedValid = true;
	}
	_typed.insert(_typed.begin() + _typedCaret, c);
	_typedCaret++;
	if ((int)_typed.size() > TYPED_TEXT_MAX) {
		int cut = (int)_typed.size() - TYPED_TEXT_MAX;
		if (cut > _typedCaret) {
			typedTextReset(false, L"too long");
			return;
		}
		_typed.erase(0, cut);
		_typedCaret -= cut;
	}
}

void typedTextBackspace(const int& count) {
	if (!_typedValid)
		return;
	for (int i = 0; i < count; i++) {
		if (_typedCaret == 0) //deleting text that was there before: the known text stays right
			break;
		_typed.erase(_typedCaret - 1, 1);
		_typedCaret--;
	}
}

void typedTextDelete() {
	if (_typedValid && _typedCaret < (int)_typed.size())
		_typed.erase(_typedCaret, 1);
}

bool typedTextMoveCaret(const int& delta) {
	if (!_typedValid)
		return false;
	int caret = _typedCaret + delta;
	if (caret > (int)_typed.size()) //Right at the end of the text: the cursor doesn't move
		caret = (int)_typed.size();
	if (caret < 0) { //the cursor goes into text OpenKey doesn't know
		typedTextReset(false, L"cursor left the known text");
		return false;
	}
	_typedCaret = caret;
	return true;
}

bool typedTextKnown() {
	return _typedValid;
}

void typedTextLogState(const wchar_t* where) {
	caretLog(L"  typed (%s): valid=%d caret=%d length=%d", where, _typedValid, _typedCaret, (int)_typed.size());
}

bool typedTextWordBeforeCaret(wstring& word) {
	word.clear();
	if (!_typedValid)
		return false;
	wchar_t next = _typedCaret < (int)_typed.size() ? _typed[_typedCaret] : 0;
	return wordFromText(_typed.substr(0, _typedCaret), next, word) == CARET_WORD_FOUND;
}
