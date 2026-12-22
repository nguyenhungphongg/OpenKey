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
#include "stdafx.h"
#include "AppDelegate.h"
#include "AppRules.h"
#include "GameMode.h"
#include "CaretWord.h"
#include "TsfBridge.h"

#pragma comment(lib, "imm32")
#define IMC_GETOPENSTATUS 0x0005

#define MASK_SHIFT				0x01
#define MASK_CONTROL			0x02
#define MASK_ALT				0x04
#define MASK_CAPITAL			0x08
#define MASK_NUMLOCK			0x10
#define MASK_WIN				0x20
#define MASK_SCROLL				0x40
#define MODIFIER_MASK			(MASK_SHIFT | MASK_CONTROL | MASK_ALT | MASK_WIN)

#define OTHER_CONTROL_KEY (_flag & MASK_ALT) || (_flag & MASK_CONTROL)
#define DYNA_DATA(macro, pos) (macro ? pData->macroData[pos] : pData->charData[pos])
#define EMPTY_HOTKEY 0xFE0000FE

static vector<string> _chromiumBrowser = {
	"chrome.exe", "brave.exe", "msedge.exe"
};

extern int vSendKeyStepByStep;
extern int vUseGrayIcon;
extern int vShowOnStartUp;
extern int vRunWithWindows;

static HHOOK hKeyboardHook;
static HHOOK hMouseHook;
static HWINEVENTHOOK hSystemEvent;
static HWINEVENTHOOK hTitleEvent;
static KBDLLHOOKSTRUCT* keyboardData;
static MSLLHOOKSTRUCT* mouseData;
static vKeyHookState* pData;
static vector<Uint16> _syncKey;
static Uint32 _flag = 0, _lastFlag = 0, _privateFlag;
static bool _flagChanged = false, _isFlagKey;
static Uint16 _keycode;
static Uint16 _newChar, _newCharHi;

static vector<Uint16> _newCharString;
static Uint16 _newCharSize;
static bool _willSendControlKey = false;

static Uint16 _uniChar[2];
static int _i, _j, _k;
static Uint32 _tempChar;

static string macroText, macroContent;
static int _languageTemp = 0; //use for smart switch key
static vector<Byte> savedSmartSwitchKeyData; ////use for smart switch key

static bool _hasJustUsedHotKey = false;

static INPUT backspaceEvent[2];
static INPUT keyEvent[2];

//game mode: foreground window is a game, send keys with scan codes
static bool _inGame = false;
static bool _autoOffByGame = false;	//Vietnamese was turned off because a game is in front
static HWND _gameWnd = NULL;

/**
 * Keys the engine understands: letters, digits, punctuation, space and editing / navigation keys
 */
static inline bool isEngineKey(const Uint16& vk) {
	return (vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9') ||
		(vk >= VK_OEM_1 && vk <= VK_OEM_3) || (vk >= VK_OEM_4 && vk <= VK_OEM_7) ||
		vk == VK_SPACE || vk == VK_BACK || vk == VK_RETURN || vk == VK_TAB || vk == VK_ESCAPE ||
		(vk >= VK_PRIOR && vk <= VK_HELP); //page up/down, end, home, arrows, select, print, execute, snapshot, insert, delete, help
}

static inline bool isLetterKey(const Uint16& vk) {
	return vk >= 'A' && vk <= 'Z';
}

/**
 * 0: normal, 1: shift, 2: caps lock (engine format).
 * Caps Lock only changes letters: Shift + 0 is always ")" even when Caps Lock is on.
 * Before, Shift + Caps Lock gave 0 for every key, so ")" was handled as "0" (remove mark in VNI): PHỎNG) -> PHONG
 */
static inline Uint8 capsStatusOf(const Uint16& vk) {
	bool shift = (_flag & MASK_SHIFT) != 0;
	bool caps = (_flag & MASK_CAPITAL) != 0;
	if (!isLetterKey(vk))
		return shift ? 1 : 0;
	if (shift && caps) return 0;
	return shift ? 1 : (caps ? 2 : 0);
}


LRESULT CALLBACK keyboardHookProcess(int nCode, WPARAM wParam, LPARAM lParam);
LRESULT CALLBACK mouseHookProcess(int nCode, WPARAM wParam, LPARAM lParam);
VOID CALLBACK winEventProcCallback(HWINEVENTHOOK hWinEventHook, DWORD dwEvent, HWND hwnd, LONG idObject, LONG idChild, DWORD dwEventThread, DWORD dwmsEventTime);
VOID CALLBACK titleEventProcCallback(HWINEVENTHOOK hWinEventHook, DWORD dwEvent, HWND hwnd, LONG idObject, LONG idChild, DWORD dwEventThread, DWORD dwmsEventTime);

static void startImeStatusTimer();
static void stopImeStatusTimer();

void loadCustomInputKeys() {
	DWORD size = 0;
	BYTE* data = OpenKeyHelper::getRegBinary(_T("vCustomInputKeys"), size);
	if (data != NULL && size == sizeof(vCustomInputKeys))
		memcpy(vCustomInputKeys, data, sizeof(vCustomInputKeys));
}

void saveCustomInputKeys() {
	OpenKeyHelper::setRegBinary(_T("vCustomInputKeys"), (const BYTE*)vCustomInputKeys, (int)sizeof(vCustomInputKeys));
}

void OpenKeyFree() {
	tsfBridgeFree();
	stopImeStatusTimer();
	UnhookWindowsHookEx(hMouseHook);
	UnhookWindowsHookEx(hKeyboardHook);
	UnhookWinEvent(hSystemEvent);
	UnhookWinEvent(hTitleEvent);
}

void OpenKeyInit() {
	APP_GET_DATA(vLanguage, 1);
	APP_GET_DATA(vInputType, 0);
	vFreeMark = 0;
	APP_GET_DATA(vCodeTable, 0);
	APP_GET_DATA(vCheckSpelling, 1);
	APP_GET_DATA(vUseModernOrthography, 0);
	APP_GET_DATA(vQuickTelex, 0);
	APP_GET_DATA(vSwitchKeyStatus, 0x7A000206);
	APP_GET_DATA(vRestoreIfWrongSpelling, 1);
	APP_GET_DATA(vFixRecommendBrowser, 1);
	APP_GET_DATA(vUseMacro, 1);
	APP_GET_DATA(vUseMacroInEnglishMode, 0);
	APP_GET_DATA(vAutoCapsMacro, 0);
	APP_GET_DATA(vSendKeyStepByStep, 1);
	APP_GET_DATA(vUseGrayIcon, 0);
	APP_GET_DATA(vShowOnStartUp, 1);
	APP_GET_DATA(vRunWithWindows, 1);
	OpenKeyHelper::registerRunOnStartup(vRunWithWindows);
	APP_GET_DATA(vUseSmartSwitchKey, 1);
	APP_GET_DATA(vUpperCaseFirstChar, 0);
	APP_GET_DATA(vAllowConsonantZFWJ, 0);
	APP_GET_DATA(vMinorityNames, 0);
	APP_GET_DATA(vTempOffSpelling, 0);
	APP_GET_DATA(vQuickStartConsonant, 0);
	APP_GET_DATA(vQuickEndConsonant, 0);
	APP_GET_DATA(vSupportMetroApp, 0);
	APP_GET_DATA(vRunAsAdmin, 0);
	APP_GET_DATA(vCreateDesktopShortcut, 0);
	APP_GET_DATA(vCheckNewVersion, 0);
	APP_GET_DATA(vRememberCode, 1);
	APP_GET_DATA(vOtherLanguage, 1);
	APP_GET_DATA(vTempOffOpenKey, 0);
	APP_GET_DATA(vAutoSwitchByIME, 1);
	APP_GET_DATA(vThemeMode, 0);
	APP_GET_DATA(vAutoRestoreVietnamese, 1);
	APP_GET_DATA(vFreeMarkPosition, 1);
	APP_GET_DATA(vUseAppRules, 1);
	appRulesLoad();
	APP_GET_DATA(vGameMode, 1);
	APP_GET_DATA(vEditAtCursor, 1);
	APP_GET_DATA(vFixChromiumBrowser, 0);
	APP_GET_DATA(vRestoreWordHotKey, EMPTY_HOTKEY);
	APP_GET_DATA(vSwitchMechanismHotKey, EMPTY_HOTKEY);
	APP_GET_DATA(vFunctionKeyModifiers, 0xFE0009FE);
	APP_GET_DATA(vFunctionKeys, 0);
	APP_GET_DATA(vFunctionKeyCodeTable, 1);
	APP_GET_DATA(vTypingMechanism, -1); //-1: not saved yet (older version)
	APP_GET_DATA(vWarnOtherIME, 1);

	//init convert tool
	APP_GET_DATA(convertToolDontAlertWhenCompleted, 0);
	APP_GET_DATA(convertToolToAllCaps, 0);
	APP_GET_DATA(convertToolToAllNonCaps, 0);
	APP_GET_DATA(convertToolToCapsFirstLetter, 0);
	APP_GET_DATA(convertToolToCapsEachWord, 0);
	APP_GET_DATA(convertToolRemoveMark, 0);
	APP_GET_DATA(convertToolFromCode, 0);
	APP_GET_DATA(convertToolToCode, 0);
	APP_GET_DATA(convertToolHotKey, EMPTY_HOTKEY);
	if (convertToolHotKey == 0) {
		convertToolHotKey = EMPTY_HOTKEY;
	}

	pData = (vKeyHookState*)vKeyInit();

	//pre-create back key
	backspaceEvent[0].type = INPUT_KEYBOARD;
	backspaceEvent[0].ki.dwFlags = 0;
	backspaceEvent[0].ki.wVk = VK_BACK;
	backspaceEvent[0].ki.wScan = (WORD)MapVirtualKeyW(VK_BACK, MAPVK_VK_TO_VSC);
	backspaceEvent[0].ki.time = 0;
	backspaceEvent[0].ki.dwExtraInfo = 1;

	backspaceEvent[1].type = INPUT_KEYBOARD;
	backspaceEvent[1].ki.dwFlags = KEYEVENTF_KEYUP;
	backspaceEvent[1].ki.wVk = VK_BACK;
	backspaceEvent[1].ki.wScan = backspaceEvent[0].ki.wScan;
	backspaceEvent[1].ki.time = 0;
	backspaceEvent[1].ki.dwExtraInfo = 1;

	//get key state
	_flag = 0;
	if (GetKeyState(VK_LSHIFT) < 0 || GetKeyState(VK_RSHIFT) < 0) _flag |= MASK_SHIFT;
	if (GetKeyState(VK_LCONTROL) < 0 || GetKeyState(VK_RCONTROL) < 0) _flag |= MASK_CONTROL;
	if (GetKeyState(VK_LMENU) < 0 || GetKeyState(VK_RMENU) < 0) _flag |= MASK_ALT;
	if (GetKeyState(VK_LWIN) < 0 || GetKeyState(VK_RWIN) < 0) _flag |= MASK_WIN;
	if (GetKeyState(VK_NUMLOCK) < 0) _flag |= MASK_NUMLOCK;
	if (GetKeyState(VK_CAPITAL) == 1) _flag |= MASK_CAPITAL;
	if (GetKeyState(VK_SCROLL) < 0) _flag |= MASK_SCROLL;

	//keys of the custom input type
	loadCustomInputKeys();

	//init and load macro data
	DWORD macroDataSize;
	BYTE* macroData = OpenKeyHelper::getRegBinary(_T("macroData"), macroDataSize);
	initMacroMap((Byte*)macroData, (int)macroDataSize);

	//init and load smart switch key data
	DWORD smartSwitchKeySize;
	BYTE* data = OpenKeyHelper::getRegBinary(_T("smartSwitchKey"), smartSwitchKeySize);
	initSmartSwitchKey((Byte*)data, (int)smartSwitchKeySize);

	//init hook
	HINSTANCE hInstance = GetModuleHandle(NULL);
	hKeyboardHook = SetWindowsHookEx(WH_KEYBOARD_LL, keyboardHookProcess, hInstance, 0);
	hMouseHook = SetWindowsHookEx(WH_MOUSE_LL, mouseHookProcess, hInstance, 0);
	hSystemEvent = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, NULL, winEventProcCallback, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
	//window title changes (browser tabs...): for per application settings with a title pattern
	hTitleEvent = SetWinEventHook(EVENT_OBJECT_NAMECHANGE, EVENT_OBJECT_NAMECHANGE, NULL, titleEventProcCallback, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);

	//check IME status periodically, so OpenKey can switch V/E right after user changes IME mode
	startImeStatusTimer();

	//edit the word at the cursor: worker thread reading the text before the cursor
	caretWordInit();

	//TSF text service (OpenKeyTSF64.dll): settings and current state
	tsfBridgeInit();
}

void saveSmartSwitchKeyData() {
	getSmartSwitchKeySaveData(savedSmartSwitchKeyData);
	OpenKeyHelper::setRegBinary(_T("smartSwitchKey"), savedSmartSwitchKeyData.data(), (int)savedSmartSwitchKeyData.size());
}

static void InsertKeyLength(const Uint8& len) {
	_syncKey.push_back(len);
}

/**
 * Windows 11 Notepad reads the character of a Unicode key event (VK_PACKET) too late: when several
 * of them are waiting, all become the last one ("gì" -> "ìì", "Ơi" -> "i"...). Tested: every time with
 * 2 characters after a backspace. For Notepad, OpenKey posts the characters straight to its edit control
 * (each message carries its own character): 12/12 correct.
 */
static HWND _postTarget = NULL;

static HWND postTargetForFrontApp() {
	if (!vSendKeyStepByStep) //clipboard mode needs Shift + Insert: keep SendInput
		return NULL;
	if (_stricmp(OpenKeyHelper::getLastAppExecuteName().c_str(), "notepad.exe") != 0)
		return NULL;
	HWND fg = GetForegroundWindow();
	GUITHREADINFO info = { sizeof(GUITHREADINFO) };
	if (fg == NULL || !GetGUIThreadInfo(GetWindowThreadProcessId(fg, NULL), &info))
		return NULL;
	return info.hwndFocus;
}

//a long macro: its events are collected and given to Windows in one SendInput (see handleMacro)
static bool _batching = false;
static vector<INPUT> _batch;

static void sendEvents(const UINT& count, INPUT* events) {
	if (_postTarget == NULL || !IsWindow(_postTarget)) {
		if (_batching) {
			_batch.insert(_batch.end(), events, events + count);
			return;
		}
		SendInput(count, events, sizeof(INPUT));
		return;
	}
	for (UINT i = 0; i < count; i++) {
		const KEYBDINPUT& k = events[i].ki;
		bool up = (k.dwFlags & KEYEVENTF_KEYUP) != 0;
		if (k.dwFlags & KEYEVENTF_UNICODE) {
			if (!up) PostMessageW(_postTarget, WM_CHAR, k.wScan, 1);
		} else {
			UINT scan = MapVirtualKeyW(k.wVk, MAPVK_VK_TO_VSC);
			LPARAM lParam = 1 | (scan << 16) | ((k.dwFlags & KEYEVENTF_EXTENDEDKEY) ? (1 << 24) : 0);
			if (up) lParam |= 0xC0000000;
			PostMessageW(_postTarget, up ? WM_KEYUP : WM_KEYDOWN, k.wVk, lParam);
		}
	}
}

static inline void prepareKeyEvent(INPUT& input, const Uint16& keycode, const bool& isPress, DWORD flag=0) {
	input.type = INPUT_KEYBOARD;
	input.ki.wVk = keycode;
	input.ki.wScan = (WORD)MapVirtualKeyW(keycode, MAPVK_VK_TO_VSC);
	if (_inGame && input.ki.wScan != 0)
		flag |= KEYEVENTF_SCANCODE; //games using DirectInput / Raw Input only read scan codes
	input.ki.dwFlags = isPress ? flag : flag|KEYEVENTF_KEYUP;
	input.ki.time = 0;
	input.ki.dwExtraInfo = 1;
}

static inline void prepareUnicodeEvent(INPUT& input, const Uint16& unicode, const bool& isPress) {
	input.type = INPUT_KEYBOARD;
	input.ki.wVk = 0;
	input.ki.wScan = unicode;
	input.ki.time = 0;
	input.ki.dwFlags = (isPress ? 0 : KEYEVENTF_KEYUP) | KEYEVENTF_UNICODE;
	input.ki.dwExtraInfo = 1;
}

static void SendCombineKey(const Uint16& key1, const Uint16& key2, const DWORD& flagKey1=0, const DWORD& flagKey2 = 0) {
	prepareKeyEvent(keyEvent[0], key1, true, flagKey1);
	sendEvents(1, keyEvent);

	prepareKeyEvent(keyEvent[0], key2, true, flagKey2);
	prepareKeyEvent(keyEvent[1], key2, false, flagKey2);
	sendEvents(2, keyEvent);

	prepareKeyEvent(keyEvent[0], key1, false, flagKey1);
	sendEvents(1, keyEvent);
}

static void SendKeyCode(Uint32 data) {
	_newChar = (Uint16)data;
	if (!(data & CHAR_CODE_MASK)) {
		if (IS_DOUBLE_CODE(vCodeTable)) //VNI
			InsertKeyLength(1);

		_newChar = keyCodeToCharacter(data);
		if (_newChar == 0) {
			_newChar = (Uint16)data;
			prepareKeyEvent(keyEvent[0], _newChar, true);
			prepareKeyEvent(keyEvent[1], _newChar, false);
			sendEvents(2, keyEvent);
		} else {
			prepareUnicodeEvent(keyEvent[0], _newChar, true);
			prepareUnicodeEvent(keyEvent[1], _newChar, false);
			sendEvents(2, keyEvent);
		}
	} else {
		if (vCodeTable == 0) { //unicode 2 bytes code
			prepareUnicodeEvent(keyEvent[0], _newChar, true);
			prepareUnicodeEvent(keyEvent[1], _newChar, false);
			sendEvents(2, keyEvent);
		} else if (vCodeTable == 1 || vCodeTable == 2 || vCodeTable == 4) { //others such as VNI Windows, TCVN3: 1 byte code
			_newCharHi = HIBYTE(_newChar);
			_newChar = LOBYTE(_newChar);

			prepareUnicodeEvent(keyEvent[0], _newChar, true);
			prepareUnicodeEvent(keyEvent[1], _newChar, false);
			sendEvents(2, keyEvent);

			if (_newCharHi > 32) {
				if (vCodeTable == 2) //VNI
					InsertKeyLength(2);
				prepareUnicodeEvent(keyEvent[0], _newCharHi, true);
				prepareUnicodeEvent(keyEvent[1], _newCharHi, false);
				sendEvents(2, keyEvent);
			} else {
				if (vCodeTable == 2) //VNI
					InsertKeyLength(1);
			}
		} else if (vCodeTable == 3) { //Unicode Compound
			_newCharHi = (_newChar >> 13);
			_newChar &= 0x1FFF;
			_uniChar[0] = _newChar;
			_uniChar[1] = _newCharHi > 0 ? (_unicodeCompoundMark[_newCharHi - 1]) : 0;
			InsertKeyLength(_newCharHi > 0 ? 2 : 1);
			prepareUnicodeEvent(keyEvent[0], _uniChar[0], true);
			prepareUnicodeEvent(keyEvent[1], _uniChar[0], false);
			sendEvents(2, keyEvent);
			if (_newCharHi > 0) {
				prepareUnicodeEvent(keyEvent[0], _uniChar[1], true);
				prepareUnicodeEvent(keyEvent[1], _uniChar[1], false);
				sendEvents(2, keyEvent);
			}
		}
	}
}

static void SendBackspace() {
	sendEvents(2, backspaceEvent);
	if (vSupportMetroApp && OpenKeyHelper::getLastAppExecuteName().compare("ApplicationFrameHost.exe") == 0) {//Metro App
		SendMessage(HWND_BROADCAST, WM_CHAR, VK_BACK, 0L);
		SendMessage(HWND_BROADCAST, WM_CHAR, VK_BACK, 0L);
	}
	if (IS_DOUBLE_CODE(vCodeTable)) { //VNI or Unicode Compound
		if (_syncKey.back() > 1) {
			/*if (!(vCodeTable == 3 && containUnicodeCompoundApp(FRONT_APP))) {
				sendEvents(2, backspaceEvent);
			}*/
			sendEvents(2, backspaceEvent);
			if (vSupportMetroApp && OpenKeyHelper::getLastAppExecuteName().compare("ApplicationFrameHost.exe") == 0) {//Metro App
				SendMessage(HWND_BROADCAST, WM_CHAR, VK_BACK, 0L);
				SendMessage(HWND_BROADCAST, WM_CHAR, VK_BACK, 0L);
			}
		}
		_syncKey.pop_back();
	}
}

static void SendEmptyCharacter() {
	if (IS_DOUBLE_CODE(vCodeTable)) //VNI or Unicode Compound
		InsertKeyLength(1);

	_newChar = 0x202F; //empty char

	prepareUnicodeEvent(keyEvent[0], _newChar, true);
	prepareUnicodeEvent(keyEvent[1], _newChar, false);
	sendEvents(2, keyEvent);
}

static void SendNewCharString(const bool& dataFromMacro = false) {
	_j = 0;
	_newCharSize = dataFromMacro ? (Uint16)pData->macroData.size() : pData->newCharCount;
	if (_newCharString.size() < _newCharSize) {
		_newCharString.resize(_newCharSize);
	}
	_willSendControlKey = false;
	
	if (_newCharSize > 0) {
		for (_k = dataFromMacro ? 0 : pData->newCharCount - 1;
			dataFromMacro ? _k < pData->macroData.size() : _k >= 0;
			dataFromMacro ? _k++ : _k--) {

			_tempChar = DYNA_DATA(dataFromMacro, _k);
			if (_tempChar & PURE_CHARACTER_MASK) {
				_newCharString[_j++] = _tempChar;
				if (IS_DOUBLE_CODE(vCodeTable)) {
					InsertKeyLength(1);
				}
			} else if (!(_tempChar & CHAR_CODE_MASK)) {
				if (IS_DOUBLE_CODE(vCodeTable)) //VNI
					InsertKeyLength(1);
				_newCharString[_j++] = keyCodeToCharacter(_tempChar);
			} else {
				_newChar = _tempChar;
				if (vCodeTable == 0) {  //unicode 2 bytes code
					_newCharString[_j++] = _newChar;
				} else if (vCodeTable == 1 || vCodeTable == 2 || vCodeTable == 4) { //others such as VNI Windows, TCVN3: 1 byte code
					_newCharHi = HIBYTE(_newChar);
					_newChar = LOBYTE(_newChar);
					_newCharString[_j++] = _newChar;

					if (_newCharHi > 32) {
						if (vCodeTable == 2) //VNI
							InsertKeyLength(2);
						_newCharString[_j++] = _newCharHi;
						_newCharSize++;
					}
					else {
						if (vCodeTable == 2) //VNI
							InsertKeyLength(1);
					}
				} else if (vCodeTable == 3) { //Unicode Compound
					_newCharHi = (_newChar >> 13);
					_newChar &= 0x1FFF;

					InsertKeyLength(_newCharHi > 0 ? 2 : 1);
					_newCharString[_j++] = _newChar;
					if (_newCharHi > 0) {
						_newCharSize++;
						_newCharString[_j++] = _unicodeCompoundMark[_newCharHi - 1];
					}

				}
			}
		}//end for
	}

	if (pData->code == vRestore || pData->code == vRestoreAndStartNewSession) { //if is restore
		if (keyCodeToCharacter(_keycode) != 0) {
			_newCharSize++;
			_newCharString[_j++] = keyCodeToCharacter(_keycode | (capsStatusOf(_keycode) ? CAPS_MASK : 0));
		} else {
			_willSendControlKey = true;
		}
	}
	if (pData->code == vRestoreAndStartNewSession) {
		startNewSession();
	}

	OpenKeyHelper::setClipboardText((LPCTSTR)_newCharString.data(), _newCharSize + 1, CF_UNICODETEXT);

	//Send shift + insert
	SendCombineKey(KEY_LEFT_SHIFT, VK_INSERT, 0, KEYEVENTF_EXTENDEDKEY);
	
	//the case when hCode is vRestore or vRestoreAndStartNewSession,
	//the word is invalid and last key is control key such as TAB, LEFT ARROW, RIGHT ARROW,...
	if (_willSendControlKey) {
		SendKeyCode(_keycode);
	}
}

bool checkHotKey(int hotKeyData, bool checkKeyCode = true) {
	if ((hotKeyData & (~0x8000)) == EMPTY_HOTKEY || !IS_HOTKEY_ON(hotKeyData))
		return false;
	if (HAS_CONTROL(hotKeyData) ^ GET_BOOL(_lastFlag & MASK_CONTROL))
		return false;
	if (HAS_OPTION(hotKeyData) ^ GET_BOOL(_lastFlag & MASK_ALT))
		return false;
	if (HAS_COMMAND(hotKeyData) ^ GET_BOOL(_lastFlag & MASK_WIN))
		return false;
	if (HAS_SHIFT(hotKeyData) ^ GET_BOOL(_lastFlag & MASK_SHIFT))
		return false;
	if (checkKeyCode) {
		if (GET_SWITCH_KEY(hotKeyData) != _keycode)
			return false;
	}
	return true;
}

/*---------------------------------------------------------------------------
 Auto turn off Vietnamese when Japanese IME is on (Hiragana/Katakana)
 and turn it on again when IME is off (half-width alphanumeric "A", English, Vietnamese...)

 IME status is checked by a timer on the main thread (NOT inside the keyboard hook):
 asking another process's IME window inside a low level hook may take too long,
 then Windows will skip/remove the hook silently (hot keys stop working).
---------------------------------------------------------------------------*/
#define IME_CHECK_INTERVAL		100	//ms
#define IME_QUICK_CHECK_DELAY	30	//ms, after user pressed an IME toggle key

static bool _autoOffByIME = false;	//Vietnamese was turned off automatically
static bool _isImeOn = false;		//cached IME open status, used by keyboard hook
static int _lastImeOn = -1;			//-1: unknown, force apply on next check
static UINT_PTR _imeTimer = 0;

/**
 * IME on (Japanese Hiragana/Katakana...): turn off Vietnamese.
 * IME off (half-width alphanumeric, English, Vietnamese...): turn on Vietnamese again if it was turned off automatically
 * and vAutoRestoreVietnamese is on.
 */
static void applyImeStatus(const bool& isImeOn) {
	if (isImeOn) {
		if (vLanguage == 1) {
			vLanguage = 0;
			_autoOffByIME = true;
			AppDelegate::getInstance()->onInputMethodChangedFromHotKey(); //update UI, don't save to smart switch key
			startNewSession();
		}
	} else if (_autoOffByIME) {
		_autoOffByIME = false;
		if (vAutoRestoreVietnamese && vLanguage == 0) {
			vLanguage = 1;
			AppDelegate::getInstance()->onInputMethodChangedFromHotKey();
			startNewSession();
		}
	}
}

/**
 * Ask IME open status of the foreground window. Return false if can not get it.
 */
static bool queryImeOpenStatus(bool& isOn) {
	HWND hWnd = GetForegroundWindow();
	if (hWnd == NULL)
		return false;

	//Use the focused window of the foreground thread if possible
	DWORD threadId = GetWindowThreadProcessId(hWnd, NULL);
	GUITHREADINFO guiInfo = { sizeof(GUITHREADINFO) };
	if (GetGUIThreadInfo(threadId, &guiInfo) && guiInfo.hwndFocus != NULL) {
		hWnd = guiInfo.hwndFocus;
		threadId = GetWindowThreadProcessId(hWnd, NULL);
	}

	//Only Japanese keyboard layout is supported. With other layouts (ENG, Vietnamese...),
	//some apps (Chromium browsers: Opera, Chrome, Edge...) still report IME "open status" = ON,
	//so don't ask the IME in this case.
	WORD lang = PRIMARYLANGID(LOWORD((DWORD_PTR)GetKeyboardLayout(threadId)));
	if (lang != LANG_JAPANESE) {
		isOn = false;
		return true;
	}

	HWND hIME = ImmGetDefaultIMEWnd(hWnd);
	if (hIME == NULL) {
		isOn = false;
		return true;
	}
	DWORD_PTR result = 0;
	if (!SendMessageTimeout(hIME, WM_IME_CONTROL, IMC_GETOPENSTATUS, 0, SMTO_ABORTIFHUNG, 50, &result))
		return false;
	isOn = result != 0;
	return true;
}

static void refreshImeStatus() {
	bool isOn;
	if (!queryImeOpenStatus(isOn))
		return;
	_isImeOn = isOn;
	if (!vAutoSwitchByIME) {
		if (_autoOffByIME)
			applyImeStatus(false); //feature is turned off, restore Vietnamese
		_lastImeOn = -1;
		return;
	}
	//only apply when IME status changed, so user can still switch V/E manually
	if (_lastImeOn != (int)isOn) {
		_lastImeOn = (int)isOn;
		applyImeStatus(isOn);
	}
}

/*---------------------------------------------------------------------------
 Game mode: when a full screen game is in front, turn Vietnamese off (W A S D... must not
 become "ư ă"...), and send keys with scan codes if user turns Vietnamese on to chat.
 Vietnamese is turned on again when the user leaves the game.
---------------------------------------------------------------------------*/
static void setGameSendStyle(const bool& game) {
	_inGame = game;
	backspaceEvent[0].ki.dwFlags = game ? KEYEVENTF_SCANCODE : 0;
	backspaceEvent[1].ki.dwFlags = KEYEVENTF_KEYUP | (game ? KEYEVENTF_SCANCODE : 0);
}

/**
 * game: fg is a game window (and game mode is on)
 * ruleApplied: a per application rule decides the language of this window, don't touch it
 */
static void updateGameState(HWND fg, const bool& game, const bool& ruleApplied) {
	if (game == _inGame && (!game || fg == _gameWnd))
		return;
	setGameSendStyle(game);
	_gameWnd = game ? fg : NULL;
	if (game) {
		if (!ruleApplied && vLanguage == 1) {
			vLanguage = 0;
			_autoOffByGame = true;
			AppDelegate::getInstance()->onInputMethodChangedFromHotKey();
			startNewSession();
		}
	} else if (_autoOffByGame) {
		_autoOffByGame = false;
		if (vLanguage == 0) {
			vLanguage = 1;
			AppDelegate::getInstance()->onInputMethodChangedFromHotKey();
			startNewSession();
		}
	}
}

static void checkGameState() {
	HWND fg = GetForegroundWindow();
	bool game = vGameMode && gameModeIsGameWindow(fg);
	updateGameState(fg, game, appRulesActive());
}

/**
 * Called when user changes the option in the main dialog
 */
void OnGameModeChanged() {
	checkGameState();
}

static VOID CALLBACK imeTimerProc(HWND hwnd, UINT uMsg, UINT_PTR idEvent, DWORD dwTime) {
	refreshImeStatus();
	//a game may switch to full screen some time after it is in front: check every second
	static int tick = 0;
	if (++tick >= 10) {
		tick = 0;
		if (vGameMode || _inGame)
			checkGameState();
	}
}

static VOID CALLBACK imeQuickTimerProc(HWND hwnd, UINT uMsg, UINT_PTR idEvent, DWORD dwTime) {
	KillTimer(NULL, idEvent);
	refreshImeStatus();
}

static void startImeStatusTimer() {
	if (_imeTimer == 0)
		_imeTimer = SetTimer(NULL, 0, IME_CHECK_INTERVAL, (TIMERPROC)imeTimerProc);
}

static void stopImeStatusTimer() {
	if (_imeTimer != 0) {
		KillTimer(NULL, _imeTimer);
		_imeTimer = 0;
	}
}

static inline bool isImeToggleKey(const DWORD& vk) {
	return vk == VK_KANJI || vk == VK_KANA || vk == VK_CONVERT || vk == VK_NONCONVERT ||
		vk == 0x16 /*VK_IME_ON*/ || vk == 0x1A /*VK_IME_OFF*/ || vk == VK_PROCESSKEY ||
		(vk >= 0xF0 && vk <= 0xF6) /*OEM keys of Japanese keyboard: Eisu, Hiragana, Hankaku/Zenkaku...*/;
}

/**
 * Called when user changes the option in the main dialog
 */
void OnAutoSwitchByIMEChanged() {
	_lastImeOn = -1;
	refreshImeStatus();
}

void switchLanguage() {
	_autoOffByIME = false; //user changed language manually, respect it
	_autoOffByGame = false;
	if (vLanguage == 0)
		vLanguage = 1;
	else
		vLanguage = 0;
	if (HAS_BEEP(vSwitchKeyStatus))
		MessageBeep(MB_OK);
	AppDelegate::getInstance()->onInputMethodChangedFromHotKey();
	if (vUseSmartSwitchKey) {
		setAppInputMethodStatus(OpenKeyHelper::getFrontMostAppExecuteName(), vLanguage | (vCodeTable << 1));
		saveSmartSwitchKeyData();
	}
	startNewSession();
}

static void SendPureCharacter(const Uint16& ch) {
	if (ch < 128)
		SendKeyCode(ch);
	else {
		prepareUnicodeEvent(keyEvent[0], ch, true);
		prepareUnicodeEvent(keyEvent[1], ch, false);
		sendEvents(2, keyEvent);
		if (IS_DOUBLE_CODE(vCodeTable)) {
			InsertKeyLength(1);
		}
	}
}

/**
 * "Fix browser autocomplete" types an empty char (U+202F) then deletes it.
 * Windows 11 Notepad breaks with it: sometimes the word is deleted ("Ơi" becomes "i"),
 * tested: 8/310 times wrong with the empty char, 0/460 without it.
 */
static bool appRejectsEmptyChar() {
	const string& exe = OpenKeyHelper::getLastAppExecuteName();
	return _stricmp(exe.c_str(), "notepad.exe") == 0;
}

static void handleMacro() {
	//One SendInput for the whole macro instead of one per character: a macro of a few thousand characters was a few thousand
	//calls made inside the keyboard hook, each waiting its turn, and the text came in slowly. One call also keeps other keys
	//from landing in the middle of it. (Not for Notepad, which gets posted messages, nor for Metro apps, which get SendMessage
	//calls between the keys.)
	_batching = (_postTarget == NULL || !IsWindow(_postTarget)) &&
		!(vSupportMetroApp && OpenKeyHelper::getLastAppExecuteName().compare("ApplicationFrameHost.exe") == 0);
	_batch.clear();
	//fix autocomplete
	if (vFixRecommendBrowser && !appRejectsEmptyChar()) {
		SendEmptyCharacter();
		pData->backspaceCount++;
	}

	//send backspace
	if (pData->backspaceCount > 0) {
		for (int i = 0; i < pData->backspaceCount; i++) {
			SendBackspace();
		}
	}
	//send real data
	if (!vSendKeyStepByStep) {
		SendNewCharString(true);
	} else {
		for (int i = 0; i < pData->macroData.size(); i++) {
			if (pData->macroData[i] & PURE_CHARACTER_MASK) {
				SendPureCharacter(pData->macroData[i]);
			} else {
				SendKeyCode(pData->macroData[i]);
			}
		}
	}
	SendKeyCode(_keycode | (_flag & MASK_SHIFT ? CAPS_MASK : 0));
	if (_batching) {
		_batching = false;
		if (!_batch.empty())
			SendInput((UINT)_batch.size(), _batch.data(), sizeof(INPUT));
		_batch.clear();
	}
}

static void syncModifierState() {
	//Note: in low level hook, the async key state is not updated with the current event yet,
	//current event is handled by SetModifierMask/UnsetModifierMask after this call.
	Uint32 flag = _flag & ~MODIFIER_MASK;
	if (GetAsyncKeyState(VK_SHIFT) & 0x8000) flag |= MASK_SHIFT;
	if (GetAsyncKeyState(VK_CONTROL) & 0x8000) flag |= MASK_CONTROL;
	if (GetAsyncKeyState(VK_MENU) & 0x8000) flag |= MASK_ALT;
	if ((GetAsyncKeyState(VK_LWIN) & 0x8000) || (GetAsyncKeyState(VK_RWIN) & 0x8000)) flag |= MASK_WIN;
	_flag = flag;
}

static bool SetModifierMask(const Uint16& vkCode) {
	// For caps lock case, toggling the flag isn't enough. We need to check the actual state, which should be done before each key press.
	// Example: the caps lock state can be changed without the key being pressed, or the key toggle is made with admin privilege, making the app not able to detect the change.
	if (GetKeyState(VK_CAPITAL) == 1) _flag |= MASK_CAPITAL;
	else _flag &= ~MASK_CAPITAL;

	if (vkCode == VK_LSHIFT || vkCode == VK_RSHIFT) _flag |= MASK_SHIFT;
	else if (vkCode == VK_LCONTROL || vkCode == VK_RCONTROL) _flag |= MASK_CONTROL;
	else if (vkCode == VK_LMENU || vkCode == VK_RMENU) _flag |= MASK_ALT;
	else if (vkCode == VK_LWIN || vkCode == VK_RWIN) _flag |= MASK_WIN;
	else if (vkCode == VK_NUMLOCK) _flag |= MASK_NUMLOCK;
	else if (vkCode == VK_SCROLL) _flag |= MASK_SCROLL;
	else { 
		_isFlagKey = false;
		return false; 
	}
	_isFlagKey = true;
	return true;
}

static bool UnsetModifierMask(const Uint16& vkCode) {
	if (vkCode == VK_LSHIFT || vkCode == VK_RSHIFT) _flag &= ~MASK_SHIFT;
	else if (vkCode == VK_LCONTROL || vkCode == VK_RCONTROL) _flag &= ~MASK_CONTROL;
	else if (vkCode == VK_LMENU || vkCode == VK_RMENU) _flag &= ~MASK_ALT;
	else if (vkCode == VK_LWIN || vkCode == VK_RWIN) _flag &= ~MASK_WIN;
	else if (vkCode == VK_NUMLOCK) _flag &= ~MASK_NUMLOCK;
	else if (vkCode == VK_SCROLL) _flag &= ~MASK_SCROLL;
	else { 
		_isFlagKey = false;
		return false; 
	}
	_isFlagKey = true;
	return true;
}

/*---------------- "edit at cursor": track the text typed in the current field ----------------*/
//character a key types in the application (key not handled by OpenKey)
static wchar_t charOfTypedKey(const UINT& vk, const UINT& scanCode) {
	BYTE state[256] = { 0 };
	if (_flag & MASK_SHIFT) state[VK_SHIFT] = 0x80;
	if (_flag & MASK_CAPITAL) state[VK_CAPITAL] = 0x01;
	wchar_t buffer[4] = { 0 };
	HKL layout = GetKeyboardLayout(GetWindowThreadProcessId(GetForegroundWindow(), NULL));
	int count = ToUnicodeEx(vk, scanCode, state, buffer, 4, 0x4 /*don't change keyboard state*/, layout);
	return count == 1 ? buffer[0] : 0;
}

static inline wchar_t charOfEngineData(const Uint32& data) {
	if (data & CHAR_CODE_MASK) return (wchar_t)(Uint16)data;
	return (wchar_t)keyCodeToCharacter(data & (CHAR_MASK | CAPS_MASK)); //other flags (standalone, end consonant...) are not in the table
}

//a key OpenKey didn't change went to the application
static void typedTextOnKey(const UINT& vk, const UINT& scanCode) {
	if (OTHER_CONTROL_KEY) { //Ctrl/Alt shortcuts: paste, undo, jump by word...
		typedTextReset(false, L"Ctrl/Alt shortcut");
		return;
	}
	bool shift = (_flag & MASK_SHIFT) != 0;
	switch (vk) {
	case VK_LEFT:
	case VK_RIGHT:
		if (shift) typedTextReset(false, L"Shift + arrow"); //text selected
		else typedTextMoveCaret(vk == VK_LEFT ? -1 : 1);
		return;
	case VK_BACK:
		typedTextBackspace(1);
		return;
	case VK_DELETE:
		typedTextDelete();
		return;
	case VK_RETURN:
		typedTextReset(true, L"Enter"); //new line or message sent: nothing before the cursor
		return;
	}
	wchar_t c = (vk >= VK_PRIOR && vk <= VK_HELP) || vk == VK_TAB || vk == VK_ESCAPE ? 0 : charOfTypedKey(vk, scanCode);
	if (c >= 0x20) typedTextInsert(c);
	else typedTextReset(false, L"key without character");
}

/*---------------- hot keys added in this version ----------------*/
static bool _pendingRestoreWord = false; //"restore word": done when the modifiers are released
static bool _keyHotKeyUsed = false; //a hot key with a key was used: nothing to check when its modifiers are released

//an unassigned key (like AutoHotkey's "menu mask key"): Windows doesn't see "modifiers pressed alone" when a hot key
//is used (Ctrl + Shift: switch keyboard layout, Win: Start menu, Alt: menu bar)
static void sendMaskKey() {
	INPUT input[2] = {};
	for (int i = 0; i < 2; i++) {
		input[i].type = INPUT_KEYBOARD;
		input[i].ki.wVk = 0xE8;
		input[i].ki.dwFlags = i ? KEYEVENTF_KEYUP : 0;
		input[i].ki.dwExtraInfo = 1;
	}
	SendInput(2, input, sizeof(INPUT));
}

//a hot key with a key is done (the key is not sent to the application)
static void keyHotKeyUsed() {
	if (_flag & MODIFIER_MASK) {
		sendMaskKey();
		_keyHotKeyUsed = true;
	}
}

//restore the current word to the typed keys ("việt" -> "vieejt")
static void restoreWordHotKey() {
	if (tsfBridgeHandlesFocus() && vLanguage == 1 && vCodeTable == 0) {
		tsfBridgeRestoreWord(); //the text service has the word
		return;
	}
	if (!vRestoreWord())
		return;
	_postTarget = postTargetForFrontApp();
	typedTextBackspace(pData->backspaceCount);
	for (int i = pData->newCharCount - 1; i >= 0 && pData->newCharCount <= MAX_BUFF; i--)
		typedTextInsert(charOfEngineData(pData->charData[i]));
	if (vFixRecommendBrowser && !appRejectsEmptyChar()) {
		SendEmptyCharacter();
		pData->backspaceCount++;
	}
	for (int i = 0; i < pData->backspaceCount && pData->backspaceCount < MAX_BUFF; i++)
		SendBackspace();
	if (!vSendKeyStepByStep) {
		SendNewCharString();
	} else {
		for (int i = pData->newCharCount - 1; i >= 0 && pData->newCharCount <= MAX_BUFF; i--)
			SendKeyCode(pData->charData[i]);
	}
}

static inline bool isHotKeyOf(const int& hotKey) {
	return GET_SWITCH_KEY(hotKey) == _keycode && checkHotKey(hotKey, GET_SWITCH_KEY(hotKey) != 0xFE);
}

//a key of a hot key (not only modifiers) is pressed: run it. Returns true if the key is used
static bool runKeyHotKey() {
	if (isHotKeyOf(vRestoreWordHotKey)) {
		if (_flag & MODIFIER_MASK) _pendingRestoreWord = true; //the text is changed when the modifiers are released
		else restoreWordHotKey();
		return true;
	}
	if (isHotKeyOf(vSwitchMechanismHotKey)) {
		PostMessage(SystemTrayHelper::getWindow(), WM_OPENKEY_ACTION, OPENKEY_ACTION_SWITCH_MECHANISM, 0);
		return true;
	}
	//modifiers + F1...F12
	if (_keycode >= VK_F1 && _keycode <= VK_F12 && (vFunctionKeys & (1 << (_keycode - VK_F1))) && (vFunctionKeyModifiers & 0xF00)) {
		if (checkHotKey((vFunctionKeyModifiers & 0xF00) | _keycode)) {
			PostMessage(SystemTrayHelper::getWindow(), WM_OPENKEY_ACTION, OPENKEY_ACTION_F1 + (_keycode - VK_F1), 0);
			return true;
		}
	}
	return false;
}

static inline bool isKeyOf(const int& hotKey, const Uint16& key) {
	return GET_SWITCH_KEY(hotKey) == key && IS_HOTKEY_ON(hotKey);
}

static inline bool isKeyOfHotKey(const Uint16& key) {
	return isKeyOf(vSwitchKeyStatus, key) || isKeyOf(convertToolHotKey, key) ||
		isKeyOf(vRestoreWordHotKey, key) || isKeyOf(vSwitchMechanismHotKey, key) ||
		(key >= VK_F1 && key <= VK_F12 && (vFunctionKeys & (1 << (key - VK_F1))));
}

LRESULT CALLBACK keyboardHookProcess(int nCode, WPARAM wParam, LPARAM lParam) {
	if (nCode < 0) {
		return CallNextHookEx(hKeyboardHook, nCode, wParam, lParam);
	}
	keyboardData = (KBDLLHOOKSTRUCT *)lParam;
	//ignore my event
	if (keyboardData->dwExtraInfo != 0) {
		return CallNextHookEx(hKeyboardHook, nCode, wParam, lParam);
	}

	//user may be changing IME mode (Hankaku/Zenkaku key, Alt + backquote, Ctrl + Space...), check IME status soon
	if ((wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN) &&
		(isImeToggleKey(keyboardData->vkCode) || (_flag & MODIFIER_MASK))) {
		SetTimer(NULL, 0, IME_QUICK_CHECK_DELAY, (TIMERPROC)imeQuickTimerProc);
	}

	//Re-sync modifier keys with the real key state before handling this event.
	//The key up event of a modifier can be lost (Win + L, Ctrl + Alt + Del, UAC dialog, typing in an
	//admin window...), then a "stuck" modifier makes all hot keys stop working.
	syncModifierState();

	//check modifier key
	if (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN) {
		//LOG(L"Key down: %d\n", keyboardData->vkCode);
		SetModifierMask((Uint16)keyboardData->vkCode);
	} else if (wParam == WM_KEYUP || wParam == WM_SYSKEYUP) {
		//LOG(L"Key up: %d\n", keyboardData->vkCode);
		UnsetModifierMask((Uint16)keyboardData->vkCode);
		if (_pendingRestoreWord && !(_flag & MODIFIER_MASK)) {
			_pendingRestoreWord = false;
			restoreWordHotKey();
		}
	}
	if (!_isFlagKey && wParam != WM_KEYUP && wParam != WM_SYSKEYUP)
		_keycode = (Uint16)keyboardData->vkCode;

	//switch language shortcut; convert hotkey
	if ((wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN) && !_isFlagKey && _keycode != 0) {
		if (!isKeyOfHotKey(_keycode)) {
			_lastFlag = 0;
		} else {
			if (GET_SWITCH_KEY(vSwitchKeyStatus) == _keycode && checkHotKey(vSwitchKeyStatus, GET_SWITCH_KEY(vSwitchKeyStatus) != 0xFE)) {
				switchLanguage();
				_hasJustUsedHotKey = true;
				keyHotKeyUsed();
				_keycode = 0;
				return -1;
			}
			if (GET_SWITCH_KEY(convertToolHotKey) == _keycode && checkHotKey(convertToolHotKey, GET_SWITCH_KEY(convertToolHotKey) != 0xFE)) {
				AppDelegate::getInstance()->onQuickConvert();
				_hasJustUsedHotKey = true;
				keyHotKeyUsed();
				_keycode = 0;
				return -1;
			}
			if (runKeyHotKey()) {
				_hasJustUsedHotKey = true;
				keyHotKeyUsed();
				_keycode = 0;
				return -1;
			}
		}
		_hasJustUsedHotKey = _lastFlag != 0;
	} else if (_isFlagKey) {
		if ((wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN) && (_lastFlag & ~_flag & MODIFIER_MASK))
			_lastFlag = _flag; //_lastFlag contains a released modifier (lost key up event), reset it
		if (_lastFlag == 0 || _lastFlag < _flag)
			_lastFlag = _flag;
		else if (_lastFlag > _flag && _keyHotKeyUsed) {
			//modifiers of a hot key with a key released: not a "modifiers only" hot key, not Ctrl / Alt alone
			if (!(_flag & MODIFIER_MASK)) _keyHotKeyUsed = false;
			_lastFlag = _flag;
			_hasJustUsedHotKey = false;
		} else if (_lastFlag > _flag) {
			//check switch
			if (checkHotKey(vSwitchKeyStatus, GET_SWITCH_KEY(vSwitchKeyStatus) != 0xFE)) {
				switchLanguage();
				_hasJustUsedHotKey = true;
			}
			if (checkHotKey(convertToolHotKey, GET_SWITCH_KEY(convertToolHotKey) != 0xFE)) {
				AppDelegate::getInstance()->onQuickConvert();
				_hasJustUsedHotKey = true;
			}
			//modifiers only hot keys
			if (GET_SWITCH_KEY(vRestoreWordHotKey) == 0xFE && checkHotKey(vRestoreWordHotKey, false)) {
				restoreWordHotKey();
				_hasJustUsedHotKey = true;
			}
			if (GET_SWITCH_KEY(vSwitchMechanismHotKey) == 0xFE && checkHotKey(vSwitchMechanismHotKey, false)) {
				PostMessage(SystemTrayHelper::getWindow(), WM_OPENKEY_ACTION, OPENKEY_ACTION_SWITCH_MECHANISM, 0);
				_hasJustUsedHotKey = true;
			}
			if (_hasJustUsedHotKey && (_flag & MODIFIER_MASK))
				sendMaskKey(); //other modifiers still down: no Windows shortcut on their release
			//check temporarily turn off spell checking
			if (vTempOffSpelling && !_hasJustUsedHotKey && _lastFlag & MASK_CONTROL) {
				vTempOffSpellChecking();
				tsfBridgeTempOffSpelling();
			}
			if (vTempOffOpenKey && !_hasJustUsedHotKey && _lastFlag & MASK_ALT) {
				vTempOffEngine();
				tsfBridgeTempOffEngine();
			}
			_lastFlag = _flag;
			_hasJustUsedHotKey = false;
		}
		_keycode = 0;
		return CallNextHookEx(hKeyboardHook, nCode, wParam, lParam);
	}

	//the OpenKey TSF text service handles the focused field: it changes the text itself, in one step
	//(English mode: the hook still handles macros)
	if (tsfBridgeHandlesFocus() && vLanguage == 1 && vCodeTable == 0) {
		if (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN) {
			vResetTyping();
			if (IS_DOUBLE_CODE(vCodeTable)) _syncKey.clear();
			typedTextReset(false, L"TSF text service");
			caretWordCancel();
		}
		return CallNextHookEx(hKeyboardHook, nCode, wParam, lParam);
	}

	//Japanese IME is on: let IME handle the key
	if (_isImeOn) {
		if (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN) typedTextReset(false, L"IME on");
		return CallNextHookEx(hKeyboardHook, nCode, wParam, lParam);
	}

	//keys that don't type a character (Caps Lock, F1..F24, numpad, media keys...) must not go to the engine:
	//before, Caps Lock was inserted into the word as a character, then Vietnamese marks stopped working
	if ((wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN) && !isEngineKey(_keycode)) {
		if (_keycode != VK_CAPITAL) { //Caps Lock doesn't move the cursor: keep the current word
			vResetTyping();
			if (IS_DOUBLE_CODE(vCodeTable)) _syncKey.clear();
			typedTextReset(false, L"key not for engine");
			caretWordCancel();
		}
		return CallNextHookEx(hKeyboardHook, nCode, wParam, lParam);
	}

	//where to send the result (Notepad: post to its edit control)
	if (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN)
		_postTarget = postTargetForFrontApp();

	//if is in english mode
	if (vLanguage == 0) {
		if (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN) {
			typedTextReset(false, L"English mode");
			caretWordCancel();
		}
		if (vUseMacro && vUseMacroInEnglishMode && (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN)) {
			vEnglishMode(((wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN) ? vKeyEventState::KeyDown : vKeyEventState::MouseDown),
				_keycode,
				isLetterKey(_keycode) ? ((_flag & MASK_SHIFT) || (_flag & MASK_CAPITAL)) : (_flag & MASK_SHIFT) != 0,
				OTHER_CONTROL_KEY);

			if (pData->code == vReplaceMaro) { //handle macro in english mode
				handleMacro();
				return NULL;
			}
		}
		return CallNextHookEx(hKeyboardHook, nCode, wParam, lParam);
	}

	//handle keyboard
	if (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN) {
		//edit the word at the cursor: the cursor was moved right after a word ("văn|"), load this word
		//so this key changes it ("văn" + "4" -> "vẵn") instead of starting a new word ("văn4")
		bool controlKey = OTHER_CONTROL_KEY;
		bool cursorKey = (_keycode >= VK_PRIOR && _keycode <= VK_DOWN) || _keycode == VK_DELETE;
		bool wasCursorMoved = caretWordPending();
		if (wasCursorMoved) {
			if (!cursorKey && !_inGame && !controlKey &&
				((_keycode >= 'A' && _keycode <= 'Z') || (_keycode >= '0' && _keycode <= '9'))) {
				wstring word, typedWord;
				CaretWordStatus status = caretWordGet(word, 120);
				bool typedFound = typedTextWordBeforeCaret(typedWord);
				//terminals: the text typed there is more reliable than what the terminal gives;
				//applications that don't give their text: use the text typed in this field
				if (typedTextKnown() && (status == CARET_WORD_UNKNOWN || caretWordIsTerminal())) {
					status = typedFound ? CARET_WORD_FOUND : CARET_WORD_NONE;
					word = typedWord;
				}
				bool loaded = status == CARET_WORD_FOUND && vLoadWordBeforeCursor(word.c_str(), (int)word.size());
				typedTextLogState(L"key");
				caretLog(L"key 0x%02X: status=%d word=\"%s\" terminal=%d loaded=%d codeTable=%d", _keycode, (int)status, word.c_str(), caretWordIsTerminal(), loaded, vCodeTable);
			}
			caretWordCancel();
		}

		//send event signal to Engine
		vKeyHandleEvent(vKeyEvent::Keyboard,
						vKeyEventState::KeyDown,
						_keycode,
						capsStatusOf(_keycode),
						OTHER_CONTROL_KEY);

		//cursor moved (or Backspace right after moving it): read the word before the cursor
		if (cursorKey || (wasCursorMoved && _keycode == VK_BACK))
			caretWordRequest();
		if (pData->code == vDoNothing) { //do nothing
			typedTextOnKey(_keycode, keyboardData->scanCode);
			if (IS_DOUBLE_CODE(vCodeTable)) { //VNI
				if (pData->extCode == 1) { //break key
					_syncKey.clear();
				} else if (pData->extCode == 2) { //delete key
					if (_syncKey.size() > 0) {
						if (_syncKey.back() > 1 && (vCodeTable == 2 || vCodeTable == 3)) {
							//send one more backspace
							sendEvents(2, backspaceEvent);
						}
						_syncKey.pop_back();
					}
				} else if (pData->extCode == 3) { //normal key
					InsertKeyLength(1);
				}
			}
			return CallNextHookEx(hKeyboardHook, nCode, wParam, lParam);
		} else if (pData->code == vWillProcess || pData->code == vRestore || pData->code == vRestoreAndStartNewSession) { //handle result signal
			//text in the application after this key (before the fixes below change backspaceCount)
			typedTextBackspace(pData->backspaceCount);
			for (int i = pData->newCharCount - 1; i >= 0 && pData->newCharCount <= MAX_BUFF; i--)
				typedTextInsert(charOfEngineData(pData->charData[i]));
			if (pData->code == vRestore || pData->code == vRestoreAndStartNewSession)
				typedTextOnKey(_keycode, keyboardData->scanCode); //the key itself is sent after the word (Enter, arrow, letter...)
			//fix autocomplete
			if (vFixRecommendBrowser && pData->extCode != 4 && !appRejectsEmptyChar()) {
				if (vFixChromiumBrowser && 
					std::find(_chromiumBrowser.begin(), _chromiumBrowser.end(), OpenKeyHelper::getLastAppExecuteName()) != _chromiumBrowser.end()) {
					SendCombineKey(KEY_LEFT_SHIFT, KEY_LEFT, 0, KEYEVENTF_EXTENDEDKEY);
					if (pData->backspaceCount == 1)
						pData->backspaceCount--;
				} else {
					SendEmptyCharacter();
					pData->backspaceCount++;
				}
			}
			
			//send backspace
			if (pData->backspaceCount > 0 && pData->backspaceCount < MAX_BUFF) {
				for (_i = 0; _i < pData->backspaceCount; _i++) {
					SendBackspace();
				}
			}

			//send new character
			if (!vSendKeyStepByStep) {
				SendNewCharString();
			} else {
				if (pData->newCharCount > 0 && pData->newCharCount <= MAX_BUFF) {
					for (int i = pData->newCharCount - 1; i >= 0; i--) {
						SendKeyCode(pData->charData[i]);
					}
				}
				if (pData->code == vRestore || pData->code == vRestoreAndStartNewSession) {
					SendKeyCode(_keycode | (capsStatusOf(_keycode) ? CAPS_MASK : 0));
				}
				if (pData->code == vRestoreAndStartNewSession) {
					startNewSession();
				}
			}
		} else if (pData->code == vReplaceMaro) { //MACRO
			typedTextReset(false, L"macro");
			handleMacro();
		}
		return -1; //consume event
	}
	return CallNextHookEx(hKeyboardHook, nCode, wParam, lParam);
}

LRESULT CALLBACK mouseHookProcess(int nCode, WPARAM wParam, LPARAM lParam) {
	mouseData = (MSLLHOOKSTRUCT *)lParam;
	switch (wParam) {
	case WM_LBUTTONDOWN:
	
	case WM_RBUTTONDOWN:
	case WM_MBUTTONDOWN:
	case WM_XBUTTONDOWN:
	case WM_NCXBUTTONDOWN:
	case WM_LBUTTONUP:
		if (wParam == WM_LBUTTONUP) {
			vKeyHandleEvent(vKeyEvent::Mouse, vKeyEventState::MouseDown, 0);
			if (IS_DOUBLE_CODE(vCodeTable)) _syncKey.clear();
			typedTextReset(false, L"left click");
			caretWordRequest(); //the click may have moved the cursor right after a word
			break;
		}
	case WM_RBUTTONUP:
	case WM_MBUTTONUP:
	case WM_XBUTTONUP:
	case WM_NCXBUTTONUP:
		//send event signal to Engine
		vKeyHandleEvent(vKeyEvent::Mouse, vKeyEventState::MouseDown, 0);
		if (IS_DOUBLE_CODE(vCodeTable)) { //VNI
			_syncKey.clear();
		}
		caretWordCancel();
		typedTextReset(false, L"mouse button");
		break;
	}
	return CallNextHookEx(hMouseHook, nCode, wParam, lParam);
}

VOID CALLBACK titleEventProcCallback(HWINEVENTHOOK hWinEventHook, DWORD dwEvent, HWND hwnd, LONG idObject, LONG idChild, DWORD dwEventThread, DWORD dwmsEventTime) {
	if (idObject != OBJID_WINDOW || idChild != CHILDID_SELF || hwnd != GetForegroundWindow())
		return;
	if (!appRulesUseTitle())
		return;
	appRulesApply(hwnd);
}

static void smartSwitchOnForeground();

VOID CALLBACK winEventProcCallback(HWINEVENTHOOK hWinEventHook, DWORD dwEvent, HWND hwnd, LONG idObject, LONG idChild, DWORD dwEventThread, DWORD dwmsEventTime) {
	HWND fg = GetForegroundWindow();
	caretWordCancel(); //another window: the word read before is not there
	vResetTyping(); //and the words typed before are not before the cursor
	typedTextReset(false, L"foreground window changed");
	bool game = vGameMode && gameModeIsGameWindow(fg);
	//per application settings win over smart switch and game mode
	if (appRulesApply(fg)) {
		vTempOffEngine(false);
		_autoOffByIME = false;
		_lastImeOn = -1;
		updateGameState(fg, game, true);
		return;
	}
	//leaving a game: turn Vietnamese on again first, then the new app's remembered language wins
	if (!game)
		updateGameState(fg, false, false);
	smartSwitchOnForeground();
	//entering a game: after smart switch, so the game is always in English mode
	if (game)
		updateGameState(fg, true, false);
}

static void smartSwitchOnForeground() {
	//smart switch key
	if (vUseSmartSwitchKey || vRememberCode) {
		string& exe = OpenKeyHelper::getFrontMostAppExecuteName();
		if (exe.compare("explorer.exe") == 0) //dont apply with windows explorer
			return;
		_languageTemp = getAppInputMethodStatus(exe, vLanguage | (vCodeTable << 1));
		vTempOffEngine(false);
		if (vUseSmartSwitchKey && (_languageTemp & 0x01) != vLanguage) {
			if (_languageTemp != -1) {
				_autoOffByIME = false; //app's remembered language takes over
				_lastImeOn = -1; //re-apply IME status of this app on next check
				vLanguage = _languageTemp;
				AppDelegate::getInstance()->onInputMethodChangedFromHotKey();
			} else {
				saveSmartSwitchKeyData();
			}
		}
		startNewSession();
		if (vRememberCode && (_languageTemp >> 1) != vCodeTable) { //for remember table code feature
			if (_languageTemp != -1) {
				AppDelegate::getInstance()->onTableCode(_languageTemp >> 1);
			} else {
				saveSmartSwitchKeyData();
			}
		}
		if (vSupportMetroApp && exe.compare("ApplicationFrameHost.exe") == 0) {//Metro App
			SendMessage(HWND_BROADCAST, WM_CHAR, VK_BACK, 0L);
			SendMessage(HWND_BROADCAST, WM_CHAR, VK_BACK, 0L);
		}
	}
}

//modifiers + F12: install the keyboard / mouse hooks again and forget the current state
//(another application may have broken the hook chain, or a modifier key is "stuck")
void OpenKeyResetHooks() {
	UnhookWindowsHookEx(hKeyboardHook);
	UnhookWindowsHookEx(hMouseHook);
	HINSTANCE hInstance = GetModuleHandle(NULL);
	hKeyboardHook = SetWindowsHookEx(WH_KEYBOARD_LL, keyboardHookProcess, hInstance, 0);
	hMouseHook = SetWindowsHookEx(WH_MOUSE_LL, mouseHookProcess, hInstance, 0);
	_flag = 0;
	_lastFlag = 0;
	_pendingRestoreWord = false;
	_keyHotKeyUsed = false;
	syncModifierState();
	vResetTyping();
	_syncKey.clear();
	typedTextReset(false, L"reset");
}
