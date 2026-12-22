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

// stdafx.h : include file for standard system include files,
// or project specific include files that are used frequently, but
// are changed infrequently
//

#pragma once

#include "targetver.h"

#define WIN32_LEAN_AND_MEAN             // Exclude rarely-used stuff from Windows headers

// Windows Header Files
#include <windows.h>

// C RunTime Header Files
#include <stdlib.h>
#include <malloc.h>
#include <memory.h>
#include <tchar.h>
#include <string>
#include <vector>

#include <shellapi.h>
#include <Commctrl.h>
#include <psapi.h>

#include "resource.h"

#include "../../../engine/Engine.h"

#include "OpenKeyManager.h"
#include "OpenKeyHelper.h"
#include "SystemTrayHelper.h"

using namespace std;

extern wchar_t _logBuffer[1024];
#define LOG(...)  wsprintfW(_logBuffer, __VA_ARGS__); \
					OutputDebugString(_logBuffer);

#define APP_SET_DATA(KEY, VAL) KEY = VAL; OpenKeyHelper::setRegInt(_T(#KEY), KEY)
#define APP_GET_DATA(KEY, DEFAULT_VAL) KEY = OpenKeyHelper::getRegInt(_T(#KEY), DEFAULT_VAL)

#define APP_CLASS _T("OpenKeyVietnameseInputMethod")

extern void saveSmartSwitchKeyData();

extern int vLanguage;
extern int vInputType;
extern int vFreeMark;
extern int vCodeTable;
extern int vCheckSpelling;
extern int vUseModernOrthography;
extern int vQuickTelex;
extern int vSwitchKeyStatus;
extern int vRestoreIfWrongSpelling;
extern int vFixRecommendBrowser;
extern int vUseMacro;
extern int vUseMacroInEnglishMode;
extern int vAutoCapsMacro;
extern int vSendKeyStepByStep;
extern int vUseSmartSwitchKey;
extern int vUpperCaseFirstChar;
extern int vUseGrayIcon;
extern int vShowOnStartUp;
extern int vRunWithWindows;
extern int vSupportMetroApp;
extern int vCreateDesktopShortcut;
extern int vRunAsAdmin;
extern int vCheckNewVersion;
extern int vRememberCode;
extern int vOtherLanguage;
extern int vTempOffOpenKey;
extern int vAutoSwitchByIME;
extern int vAutoRestoreVietnamese;
extern int vThemeMode;
extern int vFixChromiumBrowser;
extern int vRestoreWordHotKey;		//hot key: restore the current word to the typed keys
extern int vSwitchMechanismHotKey;	//hot key: Hook <-> TSF
extern int vFunctionKeyModifiers;	//modifiers (hot key format, key 0xFE) of the function key shortcuts
extern int vFunctionKeys;			//bit n: shortcut "modifiers + F(n+1)" on
extern int vFunctionKeyCodeTable;	//code table of the F4 shortcut
extern int vTypingMechanism;		//0: Hook, 1: TSF
extern int vWarnOtherIME;			//warn when another Vietnamese input method is running
void loadCustomInputKeys();			//vCustomInputKeys (engine) <-> registry
void saveCustomInputKeys();

#define WM_OPENKEY_ACTION (WM_USER + 2020)	//posted to the tray window, wParam: OPENKEY_ACTION_...
enum {
	OPENKEY_ACTION_F1 = 1,	//OPENKEY_ACTION_F1 + n: shortcut "modifiers + F(n+1)"
	OPENKEY_ACTION_SWITCH_MECHANISM = 100,
	OPENKEY_ACTION_MECHANISM_HOOK,
	OPENKEY_ACTION_MECHANISM_TSF,
	OPENKEY_ACTION_CHECK_OTHER_IME,
	OPENKEY_ACTION_CHECK_TSF,		//at startup: the installed TSF keyboard uses this version's DLL
};
